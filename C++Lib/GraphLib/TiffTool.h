#ifndef __JBXLPP_TIFF_TOOL_H_
#define __JBXLPP_TIFF_TOOL_H_

/**
@brief    gLib の TIFF 読み込みライブラリ (tiff_tool) を C++ から使うためのヘッダ
@file     TiffTool.h
@version  1.0
@author   Fumi.Iseki (C)

gLib の tiff_tool (TIFF の IFD の読み込み) を C++Lib から使うためのヘッダ．@n
TIFF の読み込み処理は gLib/tiff_tool.c をそのまま使う (TiffTool.cpp でC++としてコンパイルする)．
以前の TiffTool.cpp は修正前の tiff_tool.c の複製だったので，二重管理をやめた．

型 (TIFF_ifd, TIFFImage)，定数 (TIFF_TAG_*, TIFF_TYPE_*)，関数 (read_tiff_file() など) は
gLib/tiff_tool.h の宣言をそのまま使う．いずれも名前空間 jbxl の外 (グローバル) にある．

@attention
gLib/tiff_tool.h は C用の gdata.h を読み込むが，gdata.h の MSGraph などは C++Lib の Gdata.h (jbxl::MSGraph) と
名前が重なり，using namespace jbxl; と一緒に使うと曖昧になる．tiff_tool.h の宣言自体は gdata.h を必要としないので，
このヘッダは gdata.h を読み込まずに tiff_tool.h を読み込む．@n
画像を持つ IFD (先頭の要素) の ex_value は gLib の MSGraph (C の構造体) を指す．これを扱う場合は，
Gdata.h を読み込まない翻訳単位で gLib の gdata.h を読み込むこと．@n
read_tiff_file() の結果は free_TIFF_ifd_dem() で解放する．
*/

#include "xtools.h"

#ifndef __JBXL_GRAPHIC_DATA_H_          // gLib/gdata.h のインクルードガード
  #define __JBXL_GRAPHIC_DATA_H_
  #define __JBXLPP_TIFF_TOOL_SKIP_GDATA_H_
#endif

#include "../../gLib/tiff_tool.h"

#ifdef __JBXLPP_TIFF_TOOL_SKIP_GDATA_H_
  #undef __JBXL_GRAPHIC_DATA_H_
  #undef __JBXLPP_TIFF_TOOL_SKIP_GDATA_H_
#endif


#endif
