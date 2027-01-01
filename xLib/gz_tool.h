#ifndef  __JBXL_GZPACKING_TOOL_H_
#define  __JBXL_GZPACKING_TOOL_H_

/**
@brief   zlib を使った gzip 形式の圧縮・展開の関数の宣言 (リンクには -lz が必要)
@file    gz_tool.h
@author  Fumi.Iseki (C)
*/

//#include "tools.h"
//#include "buffer.h"
#include "xtools.h"

#include <limits.h>
#include <stddef.h>
#include <zlib.h>

/*
#ifdef WIN32
  #ifdef _DEBUG 
    #pragma  comment(lib, "zlibd.lib")
  #else 
    #pragma  comment(lib, "zlib.lib")
  #endif
#endif
*/

#define  GZIP_DEFLATE_ID1   0x78
#define  GZIP_DEFLATE_ID2   0xda

// gz_decode_data_limit() で指定できる解凍後の最大サイズ（max_output）の上限．Buffer の int で表現できる大きさ．
#define  GZ_DECODE_LIMIT_MAX  ((size_t)(INT_MAX - 16))


// gzipデータ
Buffer  gz_decode_data(Buffer enc);                             ///< 圧縮データ encを解凍する．
Buffer  gz_decode_data_limit(Buffer enc, size_t max_output);    ///< 圧縮データ encを解凍後の最大サイズ max_output以下で解凍する．
void    deflate2gzip(Buffer* def);                              ///< deflateデータを gzipのデータ構造に変換する．


// FILE I/O
int  gz_decode_fp(FILE* infp, FILE* otfp);                      ///< ファイルポインタによるファイルの解凍

int  gz_encode_gzfp(FILE* fp, gzFile* gf);                      ///< GZIPのファイルポインタを用いた ファイルの圧縮
int  gz_decode_gzfp(gzFile* gf, FILE* fp);                      ///< GZIPのファイルポインタを用いた ファイルの解凍

int  gz_encode_file(const char* ffn, const char* tfn);          ///< ファイル名による ファイルの圧縮
int  gz_decode_file(const char* ffn, const char* tfn);          ///< ファイル名による ファイルの解凍
int  gz_decode_file_replace(const char* fn, const char* dir);   ///< ファイル名による ファイルの解凍．ファイルを置き換える．

int  is_gz_data(Buffer enc);



/////////////////////////////////////////////////////
// tar
// Tar_Header, extract_tTar() 等は tar_tool.h に移した（従来どおり gz_tool.h から利用できる）．
#include "tar_tool.h"


#endif 
