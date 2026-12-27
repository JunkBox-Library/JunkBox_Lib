#ifndef  __JBXL_CPP_T_VECTOR_H_
#define  __JBXL_CPP_T_VECTOR_H_

/**
@brief    トレランス付き（信頼精度付き）ベクトル ライブラリ ヘッダ
@file     TVector.h
@author   Fumi.Iseki (C)
*/


#include "Vector.h"
#include <cmath>
#include <limits>


//
namespace jbxl {


#define  TVECTOR  TVector


/**
template<typename T=double> class TVector

トレランス付き 3次元ベクトルの定義
 */
template<typename T=double> class DllExport TVector : public Vector<T>
{
public:
    T  t;           ///< トレランス．誤差．

public:
    TVector(T X=0, T Y=0, T Z=0, T W=0, double N=0.0, double C=1.0, int D=0) { set(X, Y, Z, W, N, C, D);}
    virtual ~TVector() {}

    void    set(T X, T Y=0, T Z=0, T W=0, double N=0.0, double C=1.0, int D=0);
    void    init() { Vector<T>::init(); t = (T)0;}
};


/**
template <typename T> void TVector<T>::set(T X, T Y, T Z, T W, double N) 

3次元ベクトルに値をセット．ノルムの計算有り
*/
template <typename T> void TVector<T>::set(T X, T Y, T Z, T W, double N, double C, int D) 
{
    Vector<T>::set(X, Y, Z, N, C, D);
    t = W;

    if (N<=0.0) {
        Vector<T>::n = (T)sqrt(X*X + Y*Y + Z*Z);
    }
}


/**
template <typename T> double  ProportionVector(TVector<T> v1, TVector<T> v2, T& t)

ベクトルv1, v2が一直線上にあるかどうかをチェックする．@n
v1 = c*v2 の cを返す. tには cの誤差が入る．

@retval -HUGE_VALF  v1 と v2 が比例しない．または c を一意に決められない．このとき t は 0．
@n                  c を一意に決められないのは，v2 がトレランス内で零ベクトルの場合（v1 も零ベクトルの場合を含む），
@n                  及び v1, v2 のノルム，トレランス，分母（v2.n の二乗が 0 にアンダーフローする場合を含む），
@n                  差ベクトル，誤差 t 又は計算の途中に非有限値が現れる場合（有限の値からのオーバーフローを含む）．
@n                  T が float の場合に c 又は誤差が T の範囲を超える場合も含む．
@attention 零ベクトルどうしの組合せは比例係数が決まらないので，-HUGE_VALF を返す．
           点の一致（零ベクトル）を判定する必要がある場合は，呼出し側でこの関数を呼ぶ前に判定すること（IsAtLine() 参照）．
*/
template <typename T> double  ProportionVector(TVector<T> v1, TVector<T> v2, T& t)
{
    t = (T)0.0;
    // ノルムとトレランスに非有限値がある場合は c を一意に決められない（トレランスが Inf だと何でも比例と判定される）．
    if (!std::isfinite((double)v1.n) || !std::isfinite((double)v2.n) ||
        !std::isfinite((double)v1.t) || !std::isfinite((double)v2.t)) return -HUGE_VALF;

    // v2 がトレランス内で零ベクトルの場合は c を一意に決められない．
    T  tt = (T)(Max(v2.t, Zero_Eps));
    if (!(v2.n>=tt)) return -HUGE_VALF;

    // 分母．Zero_Eps が 0 又は極小の場合は v2.n が 0 でも上の判定を通り，また二乗が 0 にアンダーフローする場合がある．
    // 除算の前に，有限で正であることを確かめる（微小値には置き換えない）．
    double nn = (double)v2.n*(double)v2.n;
    if (!std::isfinite(nn) || !(nn>0.0)) return -HUGE_VALF;

    double cc = (v1*v2)/nn;
    if (!std::isfinite(cc)) return -HUGE_VALF;
    // 次の cc*v2 で cc を T に変換するので，T の範囲を超える場合は失敗とする（T が double の場合は常に範囲内）．
    if (Xabs(cc)>(double)(std::numeric_limits<T>::max)()) return -HUGE_VALF;

    // 比例の判定．差ベクトルのトレランス（v1.t + |cc|*v2.t）が Inf になった場合に比例と判定しないよう，有限性を確かめる．
    TVector<T> dif = v1 - cc*v2;
    if (!std::isfinite((double)dif.n) || !std::isfinite((double)dif.t)) return -HUGE_VALF;
    T tolerance = (T)Max(dif.t, Zero_Eps);
    if (!(dif.n<tolerance)) return -HUGE_VALF;  // 比例しない

    // 誤差（計算式は従来と同じ）．有限で T の範囲内の場合だけ t に入れる．失敗の場合は t=0 のまま．
    double et = (v1.n*v2.t + v2.n*v1.t)/nn;
    if (!std::isfinite(et) || Xabs(et)>(double)(std::numeric_limits<T>::max)()) return -HUGE_VALF;
    t = (T)et;
    return cc;
}



//////////////////////////////////////////////////////////////////////////////////////////
// オペレータ

template<typename T> inline TVector<T> operator - (const TVector<T> a)
{ return TVector<T>(-a.x, -a.y, -a.z, a.t, a.n); }


template<typename T> inline TVector<T> operator + (const TVector<T> a, const TVector<T> b)
{ 
    T  xx = a.x + b.x;
    T  yy = a.y + b.y;
    T  zz = a.z + b.z;
    T  tt = a.t + b.t;
    if (Xabs(xx)<tt) xx = (T)0.0;
    if (Xabs(yy)<tt) yy = (T)0.0;
    if (Xabs(zz)<tt) zz = (T)0.0;
    return TVector<T>(xx, yy, zz, tt);
}


template<typename T, typename R> inline TVector<T> operator + (const R d, const TVector<T> a)
{ return TVector<T>((T)d+a.x, (T)d+a.y, (T)d+a.z, a.t);}


template<typename T, typename R> inline TVector<T> operator + (const TVector<T> a, const R d)
{ return TVector<T>(a.x+(T)d, a.y+(T)d, a.z+(T)d, a.t);}


template<typename T> inline TVector<T> operator - (const TVector<T> a, const TVector<T> b)
{
    T  xx = a.x - b.x;
    T  yy = a.y - b.y;
    T  zz = a.z - b.z;
    T  tt = a.t + b.t;
    if (Xabs(xx)<tt) xx = (T)0.0;
    if (Xabs(yy)<tt) yy = (T)0.0;
    if (Xabs(zz)<tt) zz = (T)0.0;
    return TVector<T>(xx, yy, zz, tt);
}


template<typename T, typename R> inline TVector<T> operator - (const R d, const TVector<T> a)
{ return TVector<T>((T)d-a.x, (T)d-a.y, (T)d-a.z, a.t);}


template<typename T, typename R> inline TVector<T> operator - (const TVector<T> a, const R d)
{ return TVector<T>(a.x-(T)d, a.y-(T)d, a.z-(T)d, a.t);}


template<typename T, typename R> inline TVector<T> operator * (const R d, const TVector<T> a)
{ return TVector<T>(a.x*(T)d, a.y*(T)d, a.z*(T)d, a.t*Xabs((T)d));}


template<typename T, typename R> inline TVector<T> operator * (const TVector<T> a, const R d)
{ return TVector<T>(a.x*(T)d, a.y*(T)d, a.z*(T)d, a.t*Xabs((T)d));}


template<typename T, typename R> inline TVector<T> operator / (const TVector<T> a, const R d)
{ return TVector<T>(a.x/(T)d, a.y/(T)d, a.z/(T)d, a.t/Xabs((T)d));}


template<typename T, typename R> inline TVector<T> operator / (const R d, const TVector<T> a)
{ return TVector<T>((T)d/a.x, (T)d/a.y, (T)d/a.z, Xabs((T)d)*a.t/a.norm2());}


template <typename T> inline bool operator == (const TVector<T> v1, const TVector<T> v2)
{
    T dst = (v1.x-v2.x)*(v1.x-v2.x) + (v1.y-v2.y)*(v1.y-v2.y) + (v1.z-v2.z)*(v1.z-v2.z);
    T err = (v1.t+v2.t)*(v1.t+v2.t);
    if (dst<=err) return true;
    return false;
}


template <typename T> inline bool operator != (const TVector<T> v1, const TVector<T> v2)
{
    T dst = (v1.x-v2.x)*(v1.x-v2.x) + (v1.y-v2.y)*(v1.y-v2.y) + (v1.z-v2.z)*(v1.z-v2.z);
    T err = (v1.t+v2.t)*(v1.t+v2.t);
    if (dst>err) return true;
    return false;
}


/// Cross product  外積
template<typename T> inline TVector<T> operator ^ (const TVector<T> a, const TVector<T> b)
{
    T  xx = a.y*b.z - a.z*b.y;
    T  yy = a.z*b.x - a.x*b.z;
    T  zz = a.x*b.y - a.y*b.x;
    T  tt = (T)(a.n*b.t + a.t*b.n);
    if (Xabs(xx)<tt) xx = (T)0.0;
    if (Xabs(yy)<tt) yy = (T)0.0;
    if (Xabs(zz)<tt) zz = (T)0.0;
    return TVector<T>(xx, yy, zz, tt);
}


/// Dot product    内積
template<typename T> inline T operator * (const TVector<T> a, const TVector<T> b)
{ return  (T)(a.x*b.x + a.y*b.y + a.z*b.z);}


/// 内積の誤差
template<typename T> inline T TVectorMultiTolerance(TVector<T> a, TVector<T> b) 
{ return  (T)(a.n*b.t + a.t*b.n); }



}       // namespace


#endif

