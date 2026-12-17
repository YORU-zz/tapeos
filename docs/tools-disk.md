# ツール盤 tools.d88（FS1 ver.1 標準ディレクトリ配置）

`images/tools.d88` は、標準ディレクトリ配置
（[interface-spec §3.7.6](interface-spec.md)）の実物です。
FS1 ver.1 のデータディスクで、**単体では起動しません**
（システムディスクは ver.0 のまま、§3.7.2）。UNI DISK や
shell.d88 で起動してから差し替えて使います。空きは
146 ブロック（約 36KB）あり、作業盤としても使えます。

## 配置

| 場所 | 内容 |
|---|---|
| `/BIN` | DIR、FSUTIL、CAT、GREP、WC、SED、AWK、MORE、LESS、DIFF、PATCH、RCS、TAR、COPY、REN、DEL、REBUILD、NEWFILE、TLINK、SAR、TMAKE、TOUCH、ECHO、TRUE、FALSE、DATE、TIME、CAL、TISH |
| `/LIB` | CLIB.A（CC ライブラリアーカイブ）、STDIO.H、STRING.H、STDLIB.H、MATH.H、SCHEME.H（MATHLIB.A／MATHLIB2.A／SCHEME.A は容量のため未収録。cc.d88／cc2.d88 参照） |
| `/DOC` | INDEX.MD、GUIDE.MD、REF.MD、KANJI.MD |
| `/SAMPLE` | SUM.AWK、RE.AWK、DATA.CSV、FRUIT.TXT、FIX.SED、VEG.TXT、KANJI.TXT、PAGE.TXT、HELLO.TSH |
| ルート | PATHRUN、.SHELL（-x 実行後の前面復元用）、.FSMVEN、.FS2MOD、.FS2UTL、.CFIO、.EPOOL、TSCM、.TSCMOVL、FILER.SCM、OBASE.SCM（ブートストラップ例外、§3.7.6） |

## 使い方

1. UNI DISK（uni3.d88 等）か shell.d88 で起動します。
2. FS1 ver.1 の主張モジュールを常駐させます。標準シェルで
   `r .fsmven`、`r .fs2mod` と読み込むのが確実です
   （常駐前は ver.1 ルート自体が読めません）。
3. ディスクを tools.d88 へ差し替えます。
4. 既定 `PATH=FD0:/BIN;RD0:/BIN` のため、`/BIN` の
   コマンドは裸の名前で引けます。

```
r pathrun
g 4000 -x ECHO HELLO
g 4000 -v DIR
```

`-v` は見つかった候補パス（`FD0:/BIN/DIR`）を表示して
ロードします。実行は PATHRUN `-x`、または TISH の外部
実行（PATHRUN フォールバック）で行います。標準シェル
TMSH の `r 名前` はルートで見つからない場合に PATHRUN
へフォールバックしますが、ロード先が前面と重なるため
続く `g 4000` では実行できません（前面が再ロードされて
います）。実行形式は `-x` を使ってください。

## 制限・既知の問題（2026-12-17 実測）

- 標準シェル TMSH 単体では階層の中身は見えません
  （`f` はルートのみ）。一覧は DIR の `BIN/` 形式、
  移動・実行は FILER が代替経路です。
- **DIR の ver.1 一覧（`DIR 0 BIN/`）は現行では
  `DISK ERROR` になります**（ENUM ユーティリティ
  .FS2UTL の差し替え読込みが ver.1 データ盤で成立
  しない既存の消費者問題。ホスト側 `tools/fs1v1 dir`
  では一覧できます）。
- **FILER（TSCM）は ver.1 盤上では `ERR 05`
  （ヒープ枯渇）で起動しません**（FS2MOD 常駐で
  EPOOL 席が退避され、TSCM のオーバーレイ裏付けと
  競合する既存問題。FILER 自体は shell.d88 上で
  動作確認済みです）。
- 実機未検証です。エミュレータ（xmil）で PATH 検索・
  `-x` 実行（ECHO）・候補パス表示を確認しています。

自分用の配置を作る場合は、ホスト側 `tools/fs1v1`
（create／mkdir／put）で ver.1 像を作り、同じ配置に
置いてください。`SOURCE_DATE_EPOCH` を設定すると
mtime が固定され、像がバイト再現可能になります
（build.sh はこれで tools.d88 を生成しています）。
