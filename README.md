# xfce4-ddc-slider

DDC/CI 経由でモニターの輝度を調整する、最小限の Xfce パネルプラグインです。
輝度の読み書きには `ddcutil` を使います。

## 機能

- パネルのアイコンをクリックすると、ディスプレイ名と横向きの輝度スライダーを表示
- アイコンやスライダーの上でマウスホイールを回すと、輝度を 5 ずつ変更 (上で明るく)
- 最初に検出された DDC/CI 対応モニター 1 台が対象

## 必要なもの

- `ddcutil` (一般ユーザーで `ddcutil detect` が使えるよう、`i2c` グループへの所属などを済ませておく)
- ビルド用: `gcc`, `make`, `pkg-config`, `libxfce4panel-2.0` と `gtk+-3.0` の開発パッケージ
  (Debian 系なら `libxfce4panel-2.0-dev`, `libgtk-3-dev`)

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
