#ifndef  __JBXL_CPP_TOLERANCE_H_
#define  __JBXL_CPP_TOLERANCE_H_

/**
@brief    計算で使用する許容誤差の変数の宣言と，値を設定する関数
@file     Tolerance.h
@author   Fumi.Iseki (C)
*/

#include <cfloat>


//
namespace jbxl {


// 相対値
extern double   Vector_Tolerance;
extern double   Vertex_Tolerance;
extern double   Edge_Tolerance;
extern double   Facet_Tolerance;

// 絶対値
extern double   Abs_Vector_Tolerance;
extern double   Abs_Vertex_Tolerance;
extern double   Collision_Tolerance;        ///< 衝突判定用トレランス
extern double   Sin_Tolerance;              ///< sinθ==0 

// 1に対して 0とするトレランス
extern double   Zero_Eps;
extern double   Zero_Eps2;

/*
void SetZeroEPS(double eps);
void SetVectorTolerance(double tol);
void SetVertexTolerance(double tol);
void SetEdgeTolerance(double tol);
void SetFacetTolerance(double tol);
void SetCollisionTolerance(double tol);
void SetSINTolerance(double tol);
void SetAbsVectorTolerance(double tol);
void SetAbsVertexTolerance(double tol);
*/

/**
トレランスの設定．

トレランスは有限で 0以上の値とする．負の値，NaN，±Inf は無視する（現在の値を変更しない）．0 は設定できる．@n
SetZeroEPS() は Zero_Eps2 (=Zero_Eps*Zero_Eps) も更新する．Zero_Eps と Zero_Eps2 は常に組で設定し，Zero_Eps2 は有限で，
Zero_Eps が正なら Zero_Eps2 も正とする．そのため SetZeroEPS() は，正の eps の二乗が double の範囲を越える (inf) か 0 になる
（eps が約 1.34e154 を越える，又は約 1.6e-162 未満）場合も無視する（従来の設定を維持する）．eps==0 は設定できる (Zero_Eps2 も 0)．@n
公開変数 Zero_Eps を直接書き換える場合は，Zero_Eps2 も同じ条件で書き換えること（JunkBox_Lib と oarconv の中に Zero_Eps2 を
参照しているコードは無い）．
*/
inline bool _ValidTolerance(double tol)      { return tol>=0.0 && tol<=DBL_MAX; }      // NaN の比較は false

inline void SetZeroEPS(double eps)           { if (_ValidTolerance(eps)) { double e2 = eps*eps; if (eps==0.0 || (e2>0.0 && e2<=DBL_MAX)) { Zero_Eps = eps; Zero_Eps2 = e2;} } }
inline void SetVectorTolerance(double tol)   { if (_ValidTolerance(tol)) Vector_Tolerance = tol; }
inline void SetVertexTolerance(double tol)   { if (_ValidTolerance(tol)) Vertex_Tolerance = tol; }
inline void SetEdgeTolerance(double tol)     { if (_ValidTolerance(tol)) Edge_Tolerance = tol; }
inline void SetFacetTolerance(double tol)    { if (_ValidTolerance(tol)) Facet_Tolerance = tol; }
inline void SetCollisionTolerance(double tol){ if (_ValidTolerance(tol)) Collision_Tolerance = tol; }
inline void SetSINTolerance(double tol)      { if (_ValidTolerance(tol)) Sin_Tolerance = tol; }
inline void SetAbsVectorTolerance(double tol){ if (_ValidTolerance(tol)) Abs_Vector_Tolerance = tol; }
inline void SetAbsVertexTolerance(double tol){ if (_ValidTolerance(tol)) Abs_Vertex_Tolerance = tol; }


}       // namespace

#endif

