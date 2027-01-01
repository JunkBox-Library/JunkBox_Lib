/**
@brief    gLib の TIFF 読み込みライブラリ (tiff_tool) を C++ ライブラリに含めるためのファイル
@file     TiffTool.cpp
@version  1.0
@author   Fumi.Iseki (C)

gLib/tiff_tool.c と，それが使う gLib/gdata.c (make_MSGraph() など) を C++ としてコンパイルし，libgraphpp に含める．@n
処理の内容は gLib と同じ．gLib 側を修正すれば，再コンパイルでこちらにも反映される．

この翻訳単位は gLib の gdata.h (C の MSGraph) を読み込むので，C++Lib の Gdata.h を読み込まないこと．@n
\#include の相対パスは，インクルードするファイルのディレクトリから探されるので，
tiff_tool.c 中の "tiff_tool.h", "gdata.h" は gLib のものが使われる．
*/

#include "common++.h"                // C++ では freeNull() は jbxl::freeNull() テンプレート (Lib/tools.h のマクロは C用)
using jbxl::freeNull;

#include "../../gLib/gdata.c"
#include "../../gLib/tiff_tool.c"
