# JunkBox_Lib {#mainpage}

C 言語用の静的ライブラリ **v2.0.0** のマニュアルです．主に Linux で使用します．
ファイル，文字列，通信，データ形式，画像の処理など，よく使う関数を集めています．
C++ 用のクラスは，同じリポジトリの `C++Lib` にあり，マニュアルは別に作成します．

## フォルダ

- `Lib`：基本の関数．他のフォルダの関数も使用します．
- `xLib`：通信プロトコルやデータ形式などの拡張関数．外部のライブラリが必要なものがあります．
- `gLib`：画像の処理とファイル入出力．
- `C++Lib`：C++ 用のクラス．

## やりたいこととファイル

- 可変長のデータや文字列を扱う：[buffer.h](@ref buffer.h)
- ファイルの読み書き，文字列，ファイル名の処理：[tools.h](@ref tools.h)
- 設定ファイルの読み込み，日時，その他の拡張ツール：[xtools.h](@ref xtools.h)
- リスト，木構造：[tlist.h](@ref tlist.h)，[ttree.h](@ref ttree.h)
- XML，JSON を読む，作る：[txml.h](@ref txml.h)，[tjson.h](@ref tjson.h)
- TCP/UDP で通信する（IPv4/IPv6）：[network.h](@ref network.h)
- IPアドレスと範囲の判定：[ipaddr_tool.h](@ref ipaddr_tool.h)
- HTTP/HTTPS で通信する：[http_tool.h](@ref http_tool.h)，[https_tool.h](@ref https_tool.h)
- 暗号化，SSL/TLS，鍵の交換：[ssl_tool.h](@ref ssl_tool.h)，[dh_tool.h](@ref dh_tool.h)
- パスワードの照合：[password.h](@ref password.h)
- LLSD（OpenSimulator/Second Life のデータ）を読む：[llsd_tool.h](@ref llsd_tool.h)
- BVH（モーションデータ）を読む，書く：[bvh_tool.h](@ref bvh_tool.h)
- gzip，tar を扱う：[gz_tool.h](@ref gz_tool.h)，[tar_tool.h](@ref tar_tool.h)
- ASN.1/DER を読む：[asn1_tool.h](@ref asn1_tool.h)
- ベクトル，行列，数学関数，ノイズ：[matrix.h](@ref matrix.h)，[mt.h](@ref mt.h)，[noise.h](@ref noise.h)
- SMTP，SIP，MIME を扱う：[smtp_tool.h](@ref smtp_tool.h)，[sip_tool.h](@ref sip_tool.h)，[mime_tool.h](@ref mime_tool.h)
- データベース，LDAP を使う：[mysql_tool.h](@ref mysql_tool.h)，[bdb_tool.h](@ref bdb_tool.h)，[ldap_tool.h](@ref ldap_tool.h)
- 画像を読む，書く：[gio.h](@ref gio.h)，[jpeg_tool.h](@ref jpeg_tool.h)，[png_tool.h](@ref png_tool.h)，[jp2k_tool.h](@ref jp2k_tool.h)，[tiff_tool.h](@ref tiff_tool.h)
- 画像を処理する：[graph.h](@ref graph.h)，[gmt.h](@ref gmt.h)
- 画像を X Window に表示する：[openX.h](@ref openX.h)

関数名の一部を覚えている場合は，右上の検索か「ファイル」の一覧から探せます．

## 外部ライブラリが必要なもの

`configure` のオプションで有効にします．例：`./configure --enable-ssl --enable-jpeg --enable-ldap`

- SSL/TLS，HTTPS，共通鍵暗号（`ENABLE_SSL`）：[ssl_tool.h](@ref ssl_tool.h)，[dh_tool.h](@ref dh_tool.h)，[https_tool.h](@ref https_tool.h)
- gzip（`ENABLE_ZLIB`）：[gz_tool.h](@ref gz_tool.h)
- JPEG，PNG，JPEG 2000（`ENABLE_JPEG`，`ENABLE_PNG`，`ENABLE_OPENJPEG`）：[jpeg_tool.h](@ref jpeg_tool.h)，[png_tool.h](@ref png_tool.h)，[jp2k_tool.h](@ref jp2k_tool.h)
- LDAP，MySQL，Berkeley DB（`ENABLE_LDAP`，`ENABLE_MYSQL`，`ENABLE_BERKELEYDB`）：[ldap_tool.h](@ref ldap_tool.h)，[mysql_tool.h](@ref mysql_tool.h)，[bdb_tool.h](@ref bdb_tool.h)

## 忘れやすい約束

- **Buffer の解放**：`make_Buffer()` などで自分が作った Buffer と，関数が新しく作って返す Buffer は，使い終わったら `free_Buffer()` で解放します．構造体やリストなどが持っている Buffer を借りているだけの場合は，解放しません．`char*` も同じで，説明に「要 free」とあるものは `free()` で解放し，「禁 free」とあるものは解放しません．
- **Buffer の代入は複製ではありません**：`a = b` は同じ領域を共有します．複製するには `dup_Buffer()` を使います．
- **ソケットの失敗は負数**：0 も有効な記述子なので，`if (sock<0)` で判定します．`if (sock==0)` や `if (sock<=0)` ではありません．
- **エラー番号**：`JBXL_*_ERROR` は負数です．一覧は [jbxl_state.h](@ref jbxl_state.h) にあります．
- **Windows の通信**：最初に `init_network()`，最後に `cleanup_network()` を呼びます．
- **タイムアウトの単位は秒**：`tm` などの引数は，特に説明が無ければ秒です．
- **画像の state**：画像を読む関数は，失敗しても画像の構造体を返します．`state` が負数でないことを確かめます．

## 入っていないもの

- network4.h と cipher.h は，以前の IPv4 専用の通信関数と暗号関数です．新しい関数と同じ名前のものがあるため，このマニュアルには載せていません．

## このドキュメントの作り方

ライブラリのフォルダ（`doxygen.conf` のある場所）で，次のように実行します．

```
doxygen doxygen.conf
```

- `html` フォルダに HTML が出力されます．生成物は Git の管理には加えません．
- 継承や呼び出しの図を作るには Graphviz の `dot` が必要です（`dot` のあるフォルダを PATH に入れておきます）．無い場合は，図を無効にして実行します．

```
(cat doxygen.conf; echo "HAVE_DOT = NO") | doxygen -
```

- 説明の足りない関数を調べるには `doxygen doxygen_check.conf` を実行します．結果は `doxygen_check.log` に出力されます（HTML は作りません）．
- SSL などの条件付きの関数も載せるため，`doxygen.conf` の `PREDEFINED` でマクロを有効にしています．ここに載っている関数が，手元の構成で使えるとは限りません．
