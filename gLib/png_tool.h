#ifndef  __JBXL_PNG_TOOL_H_
#define  __JBXL_PNG_TOOL_H_

#include "xtools.h"

#ifndef HAVE_PNG_H
#ifndef DISABLE_PNG
#define DISABLE_PNG
#endif
#endif

#ifdef  DISABLE_PNG
#undef  ENABLE_PNG
#endif


#ifdef  ENABLE_PNG

/**
@brief    PNG の画像データの型 PNGImage の定義と，読み書き・変換用の C 言語用の関数の宣言
@file     png_tool.h
@version  0.9
@date     2024/07/19
@author   Fumi.Iseki (C)

@attention
*/


#include "gdata.h"
#include "image_check.h"
#include <png.h>

#ifndef PNG_SIGNATURE_SIZE
#define  PNG_SIGNATURE_SIZE  8
#endif


typedef struct
{
    int      xs;
    int      ys;
    int      col;
    int      state;
    uByte    type;
    uByte*   gp;
    //
} PNGImage;



//////////////////////////////////////////////////////////////////////////////////////////

PNGImage   read_png_file (const char* fname);
PNGImage   read_png_file_limit(const char* fname, const PNGCheckLimit* lim);   ///< 資源の制限付きで読み込む（lim==NULL は read_png_file() と同じ）
int        write_png_file(const char* fname, PNGImage* png);

WSGraph    PNGImage2WSGraph(PNGImage png);
BSGraph    PNGImage2BSGraph(PNGImage png);
PNGImage   WSGraph2PNGImage(WSGraph vp);
PNGImage   BSGraph2PNGImage(BSGraph vp);

void       free_PNGImage(PNGImage* png);


#endif      // DISABLE_PNG
#endif      // __JBXL_PNG_TOOL_H_

