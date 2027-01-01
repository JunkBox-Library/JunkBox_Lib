#ifndef  __JBXL_CPP_MATH_LIBRARY_H_
#define  __JBXL_CPP_MATH_LIBRARY_H_

/**
@brief    MathLib のヘッダをまとめて取り込むヘッダ．MathLib の変更履歴を含む
@file     MathLib.h
@version  6.0
@date     2020/11/23
@author   Fumi.Iseki (C)

@par 変更履歴
'20 11/23  float を double に変更
'15 10/01  double を float に変更
'11 10/18  Quaternion 追加 @n
'05  1/12  Vector, TVector, Matrix のメソッド名の統一 @n
'04 11/8   Vector, TVector, Matrix  *, / スカラー演算の変更(int, float, double) @n
*/

#include  "BasicLib.h"
#include  "TVector.h"
#include  "Rotation.h"
#include  "AffineTrans.h"


#define  JBXL_MATHLIB_VERSION   "v6.0 stable  '20 11/23" 
#define  JBXL_MATHLIB_NAME      "MathLib" 
#define  JBXL_MATHLIB_COPYRIGHT  "by Fumi.Iseki (C) 2004"
#define  JBXL_ATHLIB_COPYRIGHT   JBXL_MATHLIB_COPYRIGHT      ///< 旧名（M が抜けていた）．互換性のため残す


#endif
