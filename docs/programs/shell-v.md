# V：バージョン

## 用途

TMSHのバージョン表示文字列を表示します。

## 形式

```
v
```

## 引数

引数はありません。何かを付けても無視されます。

## 実行例

```
>v
TAPEOS M5 - OUROBO/ROS REPRO PROJECT
```

（上は X1 での表示です。機種によって文字列が異なります。）

## 注意・制限

- 全機種・全ビルドで使えます。
- 表示文字列は機種で異なります。
  - X1：`TAPEOS M5 - OUROBO/ROS REPRO PROJECT`
  - MZ-80B：`TAPEOS M7S5 MZ-80B - OUROBO/ROS REPRO`
  - MZ-80K：`TAPEOS M7S5 MZ-80K - OUROBO/ROS REPRO`
  - PC-8801：`TAPEOS PC88 STAGE4 - OUROBO/ROS REPRO`（ANSI シアン付き）
- X1 の `M5` は、MZ の `M7S5` と食い違って見えます。X1 だけマイルストーン表記が M5 のまま更新されていないように見えますが、意図的なものか更新漏れかは未確認です。

## 関連文書

- [標準シェルコマンド リファレンス](../command-reference.md)
- [標準シェルの最低限コマンド](../shell-commands.md)
