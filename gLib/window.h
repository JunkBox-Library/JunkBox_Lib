#ifndef  __JBXL_WINDOW_H_
#define  __JBXL_WINDOW_H_

/**
@brief   ワールド座標系で WSGraph の画像に点と線を描く関数の宣言
@file    window.h
@version 2.1
@author  Fumi.Iseki (C)
 */

#include "graph.h"


// 以下の座標系とペンの状態はスレッドごとに持つ (JBXL_THREAD_LOCAL)．
// setWindow(), wMove() などは同じスレッドの中でだけ有効．
extern JBXL_THREAD_LOCAL double  X_Dx;        ///< ワールド座標系の x成分1ドットに対するスクリーン座標系のドット数．
extern JBXL_THREAD_LOCAL double  X_Dy;        ///< ワールド座標系の y成分1ドットに対するスクリーン座標系のドット数．
extern JBXL_THREAD_LOCAL double  X_Wx;        ///< スクリーン座標系の原点に対するワールド座標系の x成分．
extern JBXL_THREAD_LOCAL double  X_Wy;        ///< スクリーン座標系の原点に対するワールド座標系の y成分．

extern JBXL_THREAD_LOCAL double  X_Now;       ///< ペンの現地点の x成分(ワールド座標系)
extern JBXL_THREAD_LOCAL double  Y_Now;       ///< ペンの現地点の y成分(ワールド座標系)

void  setWindow(WSGraph vp, double x1, double y1, double x2, double y2);
void  wSetPixel(WSGraph vp, double x1, double y1, int cc);
int   wGetPixel(WSGraph vp, double x1, double y1);
void  wLine(WSGraph vp, double x1, double y1, double x2, double y2, int cc);

void  wMove(double x1, double y1);
void  wDraw(WSGraph vp, double x1, double y1, int cc);
void  wMove_Rel(double x1, double y1);
void  wDraw_Rel(WSGraph vp, double x1, double y1, int cc);


#endif  // __JBXL_WINDOW_H_

