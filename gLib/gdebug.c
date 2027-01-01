/**
@brief    デバッグ中の画像を X Window に表示する関数と，ファイルに書き出す関数
@file
@author   Fumi.Iseki (C) 
*/

#include "gdebug.h"

#ifndef  DISABLE_X11

/**
void  disp_img(WSGraph vp, char* mesg)

デバッグ用．メッセージ mesg を標準エラー出力に出し，画像 vp を X Window に表示して，キー入力（標準入力の 1文字）を待つ．
DebugMode が OFF の場合は何もしない．

@param  vp    表示する画像
@param  mesg  表示するメッセージ
*/
void  disp_img(WSGraph vp, char* mesg)
{
    openX  xd;

    if (DebugMode==OFF) return;

    fprintf(stderr, "%s", mesg);
    fflush(stderr);
    xd = disp_image(vp, 0, 0, MONOC);
    if (xd.display==NULL) return;
    getchar();
    displayClose(xd);
}

#endif


/**
void  write_img(char* fn, WSGraph vp, char* mesg)

デバッグ用．メッセージ mesg を標準エラー出力に出し，画像 vp をファイル fn に書き込む（write_wsg_file()）．
DebugMode が OFF の場合は何もしない．

@param  fn    書き込むファイル名
@param  vp    書き込む画像
@param  mesg  表示するメッセージ
*/
void  write_img(char* fn, WSGraph vp, char* mesg)
{
    if (DebugMode==OFF) return;

    fprintf(stderr, "%s", mesg);
    fflush(stderr);
    write_wsg_file(fn, vp);
}

