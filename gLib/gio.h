#ifndef  __JBXL_GRAPHIC_IO_H_
#define  __JBXL_GRAPHIC_IO_H_


/**
@brief    C 言語用の画像ファイルの入出力関数の宣言
@file     gio.h
@version  3.1
@date     2007/06/27
@author   Fumi.Iseki (C)

@note 共通ヘッダのファイル表現はビッグエンディアンの32バイト．
CmnHead のポインタおよびメモリ上のパディングは保存しない．
長さが一致する旧36・48バイトヘッダは読み込み時に対応する．
*/


#include "gdata.h"


/// read_wsg_file() が境界データ付きのファイルを読んだときの境界データ．プロセス全体で共有する．
extern  IRBound ExRBound;


int   write_wsg_file(const char* fn, WSGraph gr); 
int   write_file_rb (const char* fn, WSGraph gr, IRBound rb);
int   write_ras_file(const char* fn, WSGraph gr); 

WSGraph read_wsg_file   (const char* fn);
WSGraph read_wsg_file_rb(const char* fn, IRBound* rb);
WSGraph read_ras_file   (const char* fn);

int   write_cmn_file(const char* fn, CmnHead* hd);
int   write_ct_file (const char* fn, CmnHead* hd); 
int   write_ras_file_obit(const char* fn, CmnHead* hd, int obit);

CmnHead  read_xxx_file  (const char* fn);
CmnHead  read_cmn_file  (const char* fn);
CmnHead  read_cmn_header(const char* fn);

CmnHead  read_ras_data (FILE* fp);                              ///< readRasData()      for C++
CmnHead  read_user_data(FILE* fp, CmnHead* hd);                 ///< readUserSetData()  for C++
CmnHead  read_ct_data  (FILE* fp);                              ///< readCTData()       for C++

int      dicom_header(FILE* fp, int fsize, int* dsize, int* xsize, int* ysize, int* depth, double* rzxy);
WSGraph  read_dicom_file(const char* fn);

#endif

