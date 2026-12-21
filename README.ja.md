# ddc-slider

[English](README.md) | 日本語

DDC/CI 経由でモニターの輝度を調整する、最小限の Xfce パネルプラグインです。
輝度の読み書きには `ddcutil` を使います。

## 機能

- パネルのアイコンをクリックすると、ディスプレイ名と横向きの輝度スライダーを表示
- アイコンやスライダーの上でマウスホイールを回すと、輝度を 5 ずつ変更 (上で明るく)
- 最初に検出された DDC/CI 対応モニター 1 台が対象
- 英語・日本語の表示に対応 (ロケールに従って切り替わります)

## 必要なもの

- `ddcutil` (一般ユーザーで `ddcutil detect` が使えるよう、`i2c` グループへの所属などを済ませておく)
- ビルド用: `gcc`, `make`, `pkg-config`, `gettext` (`msgfmt`), `libxfce4panel-2.0` と `gtk+-3.0` の開発パッケージ
  (Debian 系なら `libxfce4panel-2.0-dev`, `libgtk-3-dev`, `gettext`)

## ビルドとインストール

```sh
make
sudo make install
xfce4-panel -r
```

その後、パネルの「新しいアイテムを追加」から「DDC 輝度スライダー」を追加します。

アンインストール:

```sh
sudo make uninstall
```

## 翻訳

翻訳は `po/` に gettext の `.po` ファイルとして置いています。`ddc-slider.c` の
表示文字列を変更したら、テンプレートを再生成して既存の翻訳にマージします:

```sh
make update-po
```

新しい言語を追加するには、`po/xfce4-ddc-slider.pot` を `po/<lang>.po` にコピーして
翻訳を埋め、`ddc-slider.desktop` に `Name[<lang>]` / `Comment[<lang>]` を追加します。
