# JunkBox_Lib C++Lib {#mainpage}

Linux 用の C++ 静的ライブラリ **v2.0.0** のマニュアルです．C のライブラリ JunkBox_Lib を使用します．
Windows では，同じクラスを JunkBox_Lib++ で提供しています．

## フォルダ

- `BasicLib`：基本のクラスと，C の関数（`Lib`）．
- `ExtendLib`：BVH，ログ用のバッファと，C の拡張関数（`xLib`）．
- `GraphLib`：画像と 3D ボリュームのデータ，ファイル入出力，フィルタ．C の関数は `gLib`．
- `MathLib`：ベクトル，行列，クォータニオン，アフィン変換．
- `BREPLib`：境界表現（B-Rep）による立体と STL．
- `MeshLib`：3Dオブジェクトの作成と，DAE，OBJ，glTF/GLB，FBX 形式の出力．
- `NiLib`：OpenNI/OpenNI2 による骨格の検出．

C++ のクラスは `jbxl` 名前空間にあります．
`BasicLib/Lib`，`ExtendLib/xLib`，`GraphLib/gLib` は，コンパイル時に JunkBox_Lib の C のソースへのリンクが作られる場所です．
C の関数の説明は，JunkBox_Lib のマニュアルを見てください．リンクが作られた後でも，このマニュアルには C のソースを載せません．

## やりたいこととファイル

- 3次元，4次元のベクトル：[Vector](@ref jbxl::Vector)，[Vector4](@ref jbxl::Vector4)，誤差付きは [TVector](@ref jbxl::TVector)
- 行列：[Matrix](@ref jbxl::Matrix)
- 回転とオイラー角：[Quaternion](@ref jbxl::Quaternion)，[Rotation.h](@ref Rotation.h)
- 拡大縮小，回転，平行移動：[AffineTrans](@ref jbxl::AffineTrans)
- 画像，3D ボリューム：[MSGraph](@ref jbxl::MSGraph)，[ExMSGraph](@ref jbxl::ExMSGraph)
- 画像ファイルの読み書き：[Gio.h](@ref Gio.h)，[JpegTool.h](@ref JpegTool.h)，[PngTool.h](@ref PngTool.h)，[Jpeg2KTool.h](@ref Jpeg2KTool.h)，[TgaTool.h](@ref TgaTool.h)，[TiffTool.h](@ref TiffTool.h)
- 画像の処理，モルフォロジー，細線化：[Graph.h](@ref Graph.h)，[Gmt.h](@ref Gmt.h)，[Morph.h](@ref Morph.h)，[Thinning.h](@ref Thinning.h)
- 3Dオブジェクトを作る：[MeshObjectData](@ref jbxl::MeshObjectData)，[MaterialParam](@ref jbxl::MaterialParam)
- 3Dファイルに出力する：[ColladaXML](@ref jbxl::ColladaXML)（DAE），[OBJData](@ref jbxl::OBJData)，[GLTFData](@ref jbxl::GLTFData)，[FBXData](@ref jbxl::FBXData)，[BrepSolidList](@ref jbxl::BrepSolidList)（STL）
- STL を読む：[STL.h](@ref STL.h)
- モーションデータ（BVH）：[CBVHTool](@ref jbxl::CBVHTool)
- 処理の進み具合を表示する：[CVCounter](@ref jbxl::CVCounter)
- ファイルを安全に書き出す：[SafeOutputFile](@ref jbxl::SafeOutputFile)

## 忘れやすい約束

- **浅いコピー**：[Matrix](@ref jbxl::Matrix)，[AffineTrans](@ref jbxl::AffineTrans)，[ArrayParam](@ref jbxl::ArrayParam)，画像のクラスなどは，代入すると同じ領域を共有します．複製するには `dup()` を使います．
- **デストラクタは解放しません**：上のクラスの多くは，使い終わったら自分で `free()` を呼びます．共有している場合は，どれか 1つだけで呼びます．
- **オイラー角の成分は回転の順**：例えば `ExtEulerYZX` では x に Y軸，y に Z軸，z に X軸の回転角（ラジアン）を入れます．回転は固定座標で計算します．
- **変換の合成は右から**：`A*B` は，先に B，次に A を適用します．
- **信頼度 c が負の値は無効**：ベクトルやクォータニオンの計算に失敗すると，`c` が負になります．
- **先に JunkBox_Lib をコンパイルします**：C の関数の約束（Buffer の解放，ソケットの負数など）も同じです．

## このドキュメントの作り方

ライブラリのフォルダ（`doxygen.conf` のある場所）で，次のように実行します．

```
doxygen doxygen.conf
```

- `html` フォルダに HTML が出力されます．生成物は Git の管理には加えません．
- 継承や呼び出しの図を作るには Graphviz の `dot` が必要です．無い場合は，図を無効にして実行します．

```
(cat doxygen.conf; echo "HAVE_DOT = NO") | doxygen -
```

- 説明の足りない関数を調べるには `doxygen doxygen_check.conf` を実行します．結果は `doxygen_check.log` に出力されます（HTML は作りません）．
- SSL などの条件付きの関数も載せるため，`doxygen.conf` の `PREDEFINED` でマクロを有効にしています．ここに載っている関数が，手元の構成で使えるとは限りません．
