#ifndef  __JBXL_IMAGE_CHECK_H_
#define  __JBXL_IMAGE_CHECK_H_

/**
@brief   画像ファイル（PNG，TGA）のデータの検証と画素の基礎処理 ヘッダ
@file    image_check.h
@author  Fumi.Iseki (C)
@date    2026/12/30

メモリ上の画像ファイルのデータ（ファイル全体）を検証する．画像の変換は行わない．
gdata.h 等の画像の型に依存しないので，C（gLib）と C++（C++Lib/GraphLib）の両方から利用できる．

<ul>
<li>PNG の構造の検証（check_png_structure()）には zlib が必要（DISABLE_ZLIB の場合は常に FALSE）．</li>
<li>libpng による検証（check_png_by_libpng()）は ENABLE_PNG の場合だけ有効（png_libpng_check_enabled() で確認できる）．</li>
<li>検証に合格した画像が，既存の画像変換 API（read_png_file()，readPNGFile() 等）で変換できるとは限らない（色の種類等）．</li>
<li>read_png_fp_limit() は，C の read_png_file() / read_png_file_limit()（png_tool.c）と C++ の PNGImage::readData()
  / readPNGFileLimit()（PngTool.cpp）が共通に使う PNG の読み込みの本体（ENABLE_PNG の場合だけ有効）．</li>
</ul>
*/

#include "xtools.h"

#include <stddef.h>
#include <stdint.h>


/**
PNG の検証の制限値．png_init_check_limit() で既定値を設定してから必要な項目を変更する．
*/
typedef struct _png_check_limit {
    uint32_t  max_dim;          ///< 幅・高さの最大値（既定 32768）
    uint64_t  max_raw;          ///< IDAT の解凍後の大きさ（フィルタのバイトを含む）の最大値（既定 2^32）
    size_t    max_alloc;        ///< libpng（と zlib）が確保する領域の合計の最大値（既定 32MiB）
    size_t    max_chunk;        ///< libpng が展開する補助チャンク 1個の最大値（既定 8MiB．png_set_chunk_malloc_max()）
} PNGCheckLimit;

#define  PNG_CHECK_DEFAULT_MAX_DIM      32768
#define  PNG_CHECK_DEFAULT_MAX_RAW      ((uint64_t)1<<32)
#define  PNG_CHECK_DEFAULT_MAX_ALLOC    ((size_t)32*1024*1024)
#define  PNG_CHECK_DEFAULT_MAX_CHUNK    ((size_t)8*1024*1024)


void    png_init_check_limit(PNGCheckLimit* lim);                                           ///< PNG の検証の制限値を既定値にする
int     check_png_structure(const unsigned char* data, size_t size, const PNGCheckLimit* lim);  ///< PNG の構造を検証する（独自の検査．要 zlib）
int     check_png_by_libpng(const unsigned char* data, size_t size, const PNGCheckLimit* lim, size_t* peak);  ///< PNG を libpng で最後まで読んで検証する（ENABLE_PNG）
int     png_libpng_check_enabled(void);                                                     ///< check_png_by_libpng() が有効か
int     check_png_data(const unsigned char* data, size_t size, const PNGCheckLimit* lim);   ///< check_png_structure() と（有効なら）check_png_by_libpng()

/**
read_png_fp_limit() で読み込んだ画像．画素データは行順で，1画素は col バイト（libpng の PACKING と STRIP_16 の変換後）．
*/
typedef struct _png_read_image {
    int       xs;               ///< 幅
    int       ys;               ///< 高さ
    int       col;              ///< 1画素のバイト数（1: グレー，2: グレー＋アルファ，3: RGB，4: RGBA）
    int       type;             ///< 変換後の色の種類（PNG_COLOR_TYPE_*）．JBXL_GRAPH_IVDCOLOR_ERROR の場合も設定する
    unsigned char* gp;          ///< 画素データ（xs*ys*col バイト）．呼び出し側で free() する
} PNGReadImage;

int     read_png_fp_limit(FILE* fp, int sig_bytes, const PNGCheckLimit* lim, PNGReadImage* img);  ///< PNG を libpng で読み込む（資源の制限付き．ENABLE_PNG）

int     check_tga_data(const unsigned char* data, size_t size);                             ///< TGA の構造を検証する

int     image_plane_has_value_except(const unsigned char* plane, size_t num, unsigned char value);  ///< 画素の成分の平面に value 以外の値があるか


#endif
