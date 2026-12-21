/*
 * xfce4-ddc-slider: a minimal Xfce panel plugin that changes monitor
 * brightness over DDC/CI. Brightness is read and written by running the
 * ddcutil command asynchronously.
 */
#include <stdio.h>
#include <string.h>
#include <gtk/gtk.h>
#include <libxfce4panel/libxfce4panel.h>

#ifndef GETTEXT_PACKAGE
#define GETTEXT_PACKAGE "xfce4-ddc-slider"
#endif
#ifndef LOCALEDIR
#define LOCALEDIR "/usr/share/locale"
#endif
#include <glib/gi18n-lib.h>

#define DEBOUNCE_MS 150
#define SCROLL_STEP 5   /* brightness change per wheel step */

typedef struct {
    XfcePanelPlugin *plugin;
    GtkWidget *button;   /* toggle button on the panel */
    GtkWidget *icon;
    GtkWidget *popup;    /* popup window holding the slider */
    GtkWidget *label;    /* display name */
    GtkWidget *scale;
    gchar *bus;          /* I2C bus number (e.g. "12") */
    gint pending;        /* value waiting to be sent, or -1 */
    gboolean busy;       /* setvcp is running */
    guint debounce_id;
    gboolean updating;   /* value is being set programmatically */
} DdcPlugin;

static void send_pending(DdcPlugin *dp);

/* ---- ddcutil invocation ---- */

static GSubprocess *
run_ddcutil(const gchar *const *argv)
{
    GError *err = NULL;
    GSubprocess *p = g_subprocess_newv(argv,
                                       G_SUBPROCESS_FLAGS_STDOUT_PIPE |
                                       G_SUBPROCESS_FLAGS_STDERR_SILENCE,
                                       &err);
    if (p == NULL) {
        g_warning("ddc-slider: cannot start ddcutil: %s", err->message);
        g_error_free(err);
    }
    return p;
}

static void
set_status(DdcPlugin *dp, const gchar *tooltip, gboolean ok)
{
    gtk_widget_set_tooltip_text(dp->button, tooltip);
    gtk_widget_set_sensitive(dp->scale, ok);
}

static void
on_getvcp_done(GObject *src, GAsyncResult *res, gpointer data)
{
    DdcPlugin *dp = data;
    gchar *out = NULL;
    gint cur, max;

    g_subprocess_communicate_utf8_finish(G_SUBPROCESS(src), res, &out, NULL, NULL);
    /* example output: "VCP 10 C 50 100" */
    if (out != NULL && sscanf(out, "VCP 10 C %d %d", &cur, &max) == 2 && max > 0) {
        dp->updating = TRUE;
        gtk_range_set_range(GTK_RANGE(dp->scale), 0, max);
        gtk_range_set_value(GTK_RANGE(dp->scale), cur);
        dp->updating = FALSE;
        gchar *tip = g_strdup_printf(_("Brightness %d%%"), cur * 100 / max);
        set_status(dp, tip, TRUE);
        g_free(tip);
    } else {
        set_status(dp, _("Cannot read brightness (ddcutil getvcp 10 failed)"), FALSE);
    }
    g_free(out);
    g_object_unref(src);
}

static void
read_brightness(DdcPlugin *dp)
{
    const gchar *argv[] = { "ddcutil", "--bus", dp->bus, "getvcp", "10", "--brief", NULL };
    GSubprocess *p = run_ddcutil(argv);
    if (p != NULL)
        g_subprocess_communicate_utf8_async(p, NULL, NULL, on_getvcp_done, dp);
}

/* Take the model name from the "Monitor: MFG:Model:Serial" line of the
   detect output and show it in the label */
static void
set_display_name(DdcPlugin *dp, const gchar *from)
{
    const gchar *m = strstr(from, "Monitor:");
    const gchar *next = strstr(from, "\nDisplay ");
    gchar *line, **parts, *name;

    if (m == NULL || (next != NULL && m > next))
        return;   /* not in this display's block: keep the default label */
    m += strlen("Monitor:");
    line = g_strstrip(g_strndup(m, strcspn(m, "\n")));
    parts = g_strsplit(line, ":", 3);
    if (parts[0] != NULL && parts[1] != NULL && *g_strstrip(parts[1]) != '\0')
        name = g_strdup(parts[1]);
    else
        name = g_strdup(line);
    if (*name != '\0')
        gtk_label_set_text(GTK_LABEL(dp->label), name);
    g_free(name);
    g_strfreev(parts);
    g_free(line);
}

static void
on_detect_done(GObject *src, GAsyncResult *res, gpointer data)
{
    DdcPlugin *dp = data;
    gchar *out = NULL;
    const gchar *s;

    g_subprocess_communicate_utf8_finish(G_SUBPROCESS(src), res, &out, NULL, NULL);
    /* find "/dev/i2c-N" of the first display */
    if (out != NULL && (s = strstr(out, "/dev/i2c-")) != NULL) {
        s += strlen("/dev/i2c-");
        dp->bus = g_strndup(s, strspn(s, "0123456789"));
        set_display_name(dp, s);
        read_brightness(dp);
    } else {
        set_status(dp, _("No DDC/CI capable monitor found"), FALSE);
    }
    g_free(out);
    g_object_unref(src);
}

static void
detect_monitor(DdcPlugin *dp)
{
    const gchar *argv[] = { "ddcutil", "detect", "--brief", NULL };
    GSubprocess *p = run_ddcutil(argv);
    if (p != NULL)
        g_subprocess_communicate_utf8_async(p, NULL, NULL, on_detect_done, dp);
    else
        set_status(dp, _("ddcutil not found"), FALSE);
}

static void
on_setvcp_done(GObject *src, GAsyncResult *res, gpointer data)
{
    DdcPlugin *dp = data;
    g_subprocess_wait_finish(G_SUBPROCESS(src), res, NULL);
    g_object_unref(src);
    dp->busy = FALSE;
    send_pending(dp);   /* send the latest value if it moved meanwhile */
}

static void
send_pending(DdcPlugin *dp)
{
    gchar val[16];
    GSubprocess *p;

    if (dp->busy || dp->pending < 0 || dp->bus == NULL)
        return;
    g_snprintf(val, sizeof val, "%d", dp->pending);
    dp->pending = -1;

    const gchar *argv[] = { "ddcutil", "--bus", dp->bus, "setvcp", "10", val, NULL };
    p = run_ddcutil(argv);
    if (p != NULL) {
        dp->busy = TRUE;
        g_subprocess_wait_async(p, NULL, on_setvcp_done, dp);
    }
}

/* ---- UI ---- */

static gboolean
on_debounce(gpointer data)
{
    DdcPlugin *dp = data;
    dp->debounce_id = 0;
    send_pending(dp);
    return G_SOURCE_REMOVE;
}

static void
on_value_changed(GtkRange *range, DdcPlugin *dp)
{
    GtkAdjustment *adj = gtk_range_get_adjustment(range);
    gchar *tip = g_strdup_printf(_("Brightness %d%%"), (gint) (100 * gtk_adjustment_get_value(adj)
                                                        / gtk_adjustment_get_upper(adj)));
    gtk_widget_set_tooltip_text(dp->button, tip);
    g_free(tip);

    if (dp->updating)
        return;
    dp->pending = (gint) gtk_range_get_value(range);
    if (dp->debounce_id != 0)
        g_source_remove(dp->debounce_id);
    dp->debounce_id = g_timeout_add(DEBOUNCE_MS, on_debounce, dp);
}

static void
popup_hide(DdcPlugin *dp)
{
    if (!gtk_widget_get_visible(dp->popup))
        return;
    gdk_seat_ungrab(gdk_display_get_default_seat(gdk_display_get_default()));
    gtk_widget_hide(dp->popup);
    xfce_panel_plugin_block_autohide(dp->plugin, FALSE);
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(dp->button), FALSE);
}

static void
popup_show(DdcPlugin *dp)
{
    gint x, y;
    GdkWindow *win;

    xfce_panel_plugin_block_autohide(dp->plugin, TRUE);
    gtk_widget_show_all(dp->popup);
    xfce_panel_plugin_position_widget(dp->plugin, dp->popup, dp->button, &x, &y);
    gtk_window_move(GTK_WINDOW(dp->popup), x, y);

    /* grab pointer/keyboard to detect clicks outside the popup */
    win = gtk_widget_get_window(dp->popup);
    if (gdk_seat_grab(gdk_display_get_default_seat(gdk_display_get_default()),
                      win, GDK_SEAT_CAPABILITY_ALL, TRUE,
                      NULL, NULL, NULL, NULL) != GDK_GRAB_SUCCESS)
        g_warning("ddc-slider: grab failed");
}

static void
on_button_toggled(GtkToggleButton *button, DdcPlugin *dp)
{
    if (gtk_toggle_button_get_active(button))
        popup_show(dp);
    else
        popup_hide(dp);
}

/* close the popup when clicked outside of it */
static gboolean
on_popup_button_press(GtkWidget *w, GdkEventButton *ev, DdcPlugin *dp)
{
    GtkAllocation a;
    gtk_widget_get_allocation(w, &a);
    if (ev->window != gtk_widget_get_window(w) ||
        ev->x < 0 || ev->y < 0 || ev->x >= a.width || ev->y >= a.height) {
        /* clicks on the panel button itself are handled by its toggled signal */
        if (gtk_widget_get_window(dp->button) == NULL ||
            gdk_window_get_toplevel(ev->window) !=
            gdk_window_get_toplevel(gtk_widget_get_window(dp->button)))
            popup_hide(dp);
    }
    return FALSE;
}

static gboolean
on_popup_key_press(GtkWidget *w, GdkEventKey *ev, DdcPlugin *dp)
{
    if (ev->keyval == GDK_KEY_Escape) {
        popup_hide(dp);
        return TRUE;
    }
    return FALSE;
}

/* change brightness with the wheel over the button or slider (up/right = brighter) */
static gboolean
on_scroll(GtkWidget *w, GdkEventScroll *ev, DdcPlugin *dp)
{
    gdouble v = gtk_range_get_value(GTK_RANGE(dp->scale));
    gdouble step = SCROLL_STEP;

    if (!gtk_widget_get_sensitive(dp->scale))
        return FALSE;
    if (ev->direction == GDK_SCROLL_UP || ev->direction == GDK_SCROLL_RIGHT)
        gtk_range_set_value(GTK_RANGE(dp->scale), v + step);
    else if (ev->direction == GDK_SCROLL_DOWN || ev->direction == GDK_SCROLL_LEFT)
        gtk_range_set_value(GTK_RANGE(dp->scale), v - step);
    else if (ev->direction == GDK_SCROLL_SMOOTH)
        gtk_range_set_value(GTK_RANGE(dp->scale), v + (ev->delta_x - ev->delta_y) * step);
    return TRUE;
}

static gboolean
on_size_changed(XfcePanelPlugin *plugin, gint size, DdcPlugin *dp)
{
    size /= xfce_panel_plugin_get_nrows(plugin);
    gtk_widget_set_size_request(dp->button, size, size);
    gtk_image_set_pixel_size(GTK_IMAGE(dp->icon), xfce_panel_plugin_get_icon_size(plugin));
    return TRUE;
}

static void
on_free(XfcePanelPlugin *plugin, DdcPlugin *dp)
{
    if (dp->debounce_id != 0)
        g_source_remove(dp->debounce_id);
    popup_hide(dp);
    gtk_widget_destroy(dp->popup);
    g_clear_pointer(&dp->bus, g_free);
    /* dp itself is not freed because a running ddcutil callback may still use it
       (harmless: the whole process exits when the plugin is removed) */
}

static void
on_about(XfcePanelPlugin *plugin, gpointer data)
{
    gtk_show_about_dialog(NULL,
                          "program-name", _("DDC Brightness Slider"),
                          "comments", _("Adjust DDC/CI monitor brightness via ddcutil"),
                          "logo-icon-name", "display-brightness",
                          NULL);
}

static void
ddc_slider_construct(XfcePanelPlugin *plugin)
{
    GtkWidget *frame, *box;
    DdcPlugin *dp = g_new0(DdcPlugin, 1);
    dp->plugin = plugin;
    dp->pending = -1;

    bindtextdomain(GETTEXT_PACKAGE, LOCALEDIR);
    bind_textdomain_codeset(GETTEXT_PACKAGE, "UTF-8");

    xfce_panel_plugin_set_small(plugin, TRUE);

    /* button on the panel */
    dp->button = xfce_panel_create_toggle_button();
    dp->icon = gtk_image_new_from_icon_name("display-brightness-symbolic",
                                            GTK_ICON_SIZE_BUTTON);
    gtk_container_add(GTK_CONTAINER(dp->button), dp->icon);
    gtk_widget_add_events(dp->button, GDK_SCROLL_MASK);
    gtk_container_add(GTK_CONTAINER(plugin), dp->button);
    xfce_panel_plugin_add_action_widget(plugin, dp->button);
    gtk_widget_show_all(dp->button);

    /* popup shown on click (display name + horizontal slider, right = brighter) */
    dp->popup = gtk_window_new(GTK_WINDOW_POPUP);
    gtk_window_set_type_hint(GTK_WINDOW(dp->popup), GDK_WINDOW_TYPE_HINT_POPUP_MENU);
    frame = gtk_frame_new(NULL);
    gtk_frame_set_shadow_type(GTK_FRAME(frame), GTK_SHADOW_OUT);
    box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
    g_object_set(box, "margin", 8, NULL);
    dp->label = gtk_label_new(_("Display"));
    gtk_label_set_xalign(GTK_LABEL(dp->label), 0.0);
    gtk_label_set_ellipsize(GTK_LABEL(dp->label), PANGO_ELLIPSIZE_END);
    dp->scale = gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL, 0, 100, 1);
    gtk_scale_set_draw_value(GTK_SCALE(dp->scale), TRUE);
    gtk_scale_set_value_pos(GTK_SCALE(dp->scale), GTK_POS_RIGHT);
    gtk_scale_set_digits(GTK_SCALE(dp->scale), 0);
    gtk_range_set_increments(GTK_RANGE(dp->scale), SCROLL_STEP, SCROLL_STEP);
    gtk_widget_set_size_request(dp->scale, 200, -1);
    gtk_widget_add_events(dp->scale, GDK_SCROLL_MASK | GDK_SMOOTH_SCROLL_MASK);
    gtk_container_set_border_width(GTK_CONTAINER(frame), 0);
    gtk_box_pack_start(GTK_BOX(box), dp->label, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), dp->scale, FALSE, FALSE, 0);
    gtk_container_add(GTK_CONTAINER(frame), box);
    gtk_container_add(GTK_CONTAINER(dp->popup), frame);
    gtk_widget_add_events(dp->popup, GDK_BUTTON_PRESS_MASK | GDK_KEY_PRESS_MASK);

    set_status(dp, _("Detecting monitor…"), FALSE);

    g_signal_connect(dp->scale, "value-changed", G_CALLBACK(on_value_changed), dp);
    g_signal_connect(dp->button, "toggled", G_CALLBACK(on_button_toggled), dp);
    g_signal_connect(dp->button, "scroll-event", G_CALLBACK(on_scroll), dp);
    g_signal_connect(dp->scale, "scroll-event", G_CALLBACK(on_scroll), dp);
    g_signal_connect(dp->popup, "button-press-event", G_CALLBACK(on_popup_button_press), dp);
    g_signal_connect(dp->popup, "key-press-event", G_CALLBACK(on_popup_key_press), dp);
    g_signal_connect(plugin, "size-changed", G_CALLBACK(on_size_changed), dp);
    g_signal_connect(plugin, "free-data", G_CALLBACK(on_free), dp);
    xfce_panel_plugin_menu_show_about(plugin);
    g_signal_connect(plugin, "about", G_CALLBACK(on_about), NULL);

    detect_monitor(dp);
}

XFCE_PANEL_PLUGIN_REGISTER(ddc_slider_construct);
