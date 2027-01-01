#ifndef  __JBXL_CPP_T_VECTOR_H_
#define  __JBXL_CPP_T_VECTOR_H_

/**
@brief    許容誤差 (トレランス) を持つ 3次元ベクトルのテンプレートクラス TVector と，誤差を考慮した比較・演算
@file     TVector.h
@author   Fumi.Iseki (C)
*/


#include "Vector.h"
#include <cmath>
#include <limits>
#include <type_traits>


//
namespace jbxl {


#define  TVECTOR  TVector


/**
<code>template&lt;typename T=double&gt; class TVector</code>

トレランス付き 3次元ベクトルの定義．@n
トレランス t は，ベクトルのユークリッドノルムで測った（座標の）最大絶対誤差と解する（operator == と同じ解釈．有限で非負の値を前提とする）．@n
ただし，加減算と外積では |成分|<t の成分を 0 にする（成分スナップ）．スナップで動かした距離はトレランスに加える．@n
トレランスの伝播は幾何的な誤差の上界であり，浮動小数点の丸め誤差は含まない．
<ul>
<li>加減算：ta + tb（＋成分スナップの移動量）．</li>
<li>内積・外積：||a||*tb + ||b||*ta + ta*tb（二次項を含む．ノルムは座標から計算する．TVectorMultiTolerance()）．</li>
<li>比例係数（ProportionVector()）：(v1.t + |c|*v2.t)/(||v2|| - v2.t)（非線形の保守的な上界．真値が同じ係数で比例すると仮定したもの）．</li>
<li>スカラーとの除算，scalar / TVector，normalize() の契約は各関数の説明を参照．
中間の積・商は，必要な場合は仮数と指数に分けて計算し，表現できる正の上界を 0 や Inf にしない．</li>
</ul>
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
    TVector<T> normalize(void);     ///< Vector<T>::normalize() を隠す．t を更新し TVector を返す．
};


// 後で定義する補助関数の宣言
template<typename T, typename R> inline bool _TVectorFloatInRange(R v, const std::false_type&);
template<typename T, typename R> inline bool _TVectorFloatInRange(R, const std::true_type&);
template<typename T> inline T _TVectorErrorToT(double e);


/*
仮数と指数に分けた計算の補助関数．非負の誤差上界を，途中でオーバーフロー・アンダーフローさせずに計算するために使う．
*/
/// 3次元ベクトルのノルムを sn*2^e (sn は 0.5 以上 sqrt(3) 未満．零ベクトルなら sn=0, e=0) で返す．座標は有限であること．
inline double _TVectorScaledNorm3(double x, double y, double z, int& e)
{
    e = 0;
    double mx = Max(Xabs(x), Max(Xabs(y), Xabs(z)));
    if (!(mx>0.0)) return 0.0;
    std::frexp(mx, &e);
    double sx = std::ldexp(x, -e), sy = std::ldexp(y, -e), sz = std::ldexp(z, -e);
    return std::sqrt(sx*sx + sy*sy + sz*sz);
}


/// m[i]*2^k[i]（m[i] は 0 以上の有限の値）の和．double の範囲を超える場合は +Inf．正の和が double で 0 になる場合は最小の正の値（非正規化数）．
inline double _TVectorScaledSum(const double* m, const int* k, int n)
{
    int  km  = 0;
    bool any = false;
    for (int i=0; i<n; i++) {
        if (m[i]>0.0) {
            if (!any || k[i]>km) km = k[i];
            any = true;
        }
    }
    if (!any) return 0.0;
    double ss = 0.0;
    for (int i=0; i<n; i++) if (m[i]>0.0) ss += std::ldexp(m[i], k[i] - km);
    double rr = std::ldexp(ss, km);
    if (rr==0.0) rr = std::numeric_limits<double>::denorm_min();
    return rr;
}


/**
<code>template &lt;typename T&gt; TVector&lt;T&gt; TVector&lt;T&gt;::normalize(void)</code>

単位ベクトルにし，トレランスを更新する（浮動小数点型だけ）．@n
n=||v||, r=t/n とすると，誤差球内の真値を正規化した方向との距離（弦の長さ）は sqrt(2-2*sqrt(1-r^2)) 以下．
r が小さい場合の打消しを避けるため，同じ値の sqrt(2)*r/sqrt(1+sqrt((1-r)*(1+r))) で計算する．
<ul>
<li>座標又は t が非有限，t が負：座標と t を NaN，n=0 にする（無効）．</li>
<li>n<=t，又は n<Zero_Eps（零ベクトルを含む）：方向を保証できないので，零ベクトル，t=+Inf，n=0 にする（失敗）．</li>
<li>それ以外：単位ベクトル，n=1．c と d は変えない．@n
ノルム，r，誤差は仮数と指数に分けて計算する（ノルムが double の範囲を超える場合や，r が double で表せないほど小さい場合も
誤差を 0 にしない．正の上界が T で 0 になる場合は T の最小の正の値）．</li>
</ul>
*/
template <typename T> TVector<T> TVector<T>::normalize(void)
{
    static_assert(!std::numeric_limits<T>::is_integer, "TVector: normalize() is defined only for floating point types");
    const T qnan = std::numeric_limits<T>::quiet_NaN();
    double xx = (double)this->x, yy = (double)this->y, zz = (double)this->z, tt = (double)t;
    if (!std::isfinite(xx) || !std::isfinite(yy) || !std::isfinite(zz) || !std::isfinite(tt) || tt<0.0) {
        this->x = this->y = this->z = qnan; t = qnan; this->n = 0.0;
        return *this;
    }
    double eps = Zero_Eps;
    if (!(eps>0.0)) eps = 0.0;
    // 2のべき乗でスケーリングしてからノルムを求める（ノルムが double の範囲を超える場合も方向は求まる）．
    // n>t の判定と r=t/n もスケーリングしたまま計算する（n が Inf，r が 0 に丸められて誤差 0 になるのを避ける）．
    int ex = 0;
    double sn = _TVectorScaledNorm3(xx, yy, zz, ex);      // ノルム = sn*2^ex（零ベクトルでなければ sn は 0.5 以上）
    double sx = std::ldexp(xx, -ex), sy = std::ldexp(yy, -ex), sz = std::ldexp(zz, -ex);
    double nn = std::ldexp(sn, ex);                       // Zero_Eps との比較だけに使う（範囲外なら Inf）
    int kt = 0;
    double mt = std::frexp(tt, &kt);                      // t = mt*2^kt（t=0 なら mt=0）
    bool   gt = false;                                    // n>t
    if (sn>0.0) {
        int dk = ex - kt;
        if (mt==0.0 || dk>=2) gt = true;                  // sn*4 >= 2 > mt
        else if (dk<=-2) gt = false;                      // sn/4 < 0.5 <= mt
        else gt = std::ldexp(sn, dk)>mt;                  // 2のべき乗の倍なので誤差なし
    }
    if (!(sn>0.0) || !gt || !(nn>=eps)) {
        this->x = this->y = this->z = (T)0; t = std::numeric_limits<T>::infinity(); this->n = 0.0;
        return *this;
    }
    double rm = mt/sn;                                    // r = rm*2^kr（0 以上 1 未満）
    int    kr = kt - ex;
    double rr = std::ldexp(rm, kr);                       // 係数の計算だけに使う（0 に丸められても係数は 1 になる）
    double ff = std::sqrt(2.0)/std::sqrt(1.0 + std::sqrt((1.0 - rr)*(1.0 + rr)));
    double em = rm*ff;
    double er = _TVectorScaledSum(&em, &kr, 1);           // 正の上界は 0 にしない
    this->x = (T)(sx/sn); this->y = (T)(sy/sn); this->z = (T)(sz/sn);
    t = _TVectorErrorToT<T>(er);
    this->n = 1.0;
    return *this;
}


/**
<code>template &lt;typename T&gt; void TVector&lt;T&gt;::set(T X, T Y, T Z, T W, double N)</code>

3次元ベクトルに値をセット．ノルムの計算有り（N<=0.0 の場合．Vector<T>::set() で VectorNorm3() により double で計算する）
*/
template <typename T> void TVector<T>::set(T X, T Y, T Z, T W, double N, double C, int D) 
{
    Vector<T>::set(X, Y, Z, N, C, D);
    t = W;
}


/**
<code>template &lt;typename W&gt; inline bool _TVectorWithin(W dx, W dy, W dz, W tol)</code>

ベクトル (dx, dy, dz) のユークリッドノルムが tol 以下かどうか．全ての値は有限で，tol は非負であること．@n
2のべき乗でスケーリングしてから二乗を比較する（二乗のオーバーフロー／アンダーフローを避ける）．
2のべき乗のスケーリングは誤差を生じないので，オーバーフロー／アンダーフローがない場合は単純な二乗の比較と同じ結果になる．
*/
template <typename W> inline bool _TVectorWithin(W dx, W dy, W dz, W tol)
{
    W mx = Max(Xabs(dx), Max(Xabs(dy), Max(Xabs(dz), tol)));
    if (mx==(W)0) return true;

    int ex = 0;
    std::frexp(mx, &ex);
    dx  = std::ldexp(dx,  -ex);
    dy  = std::ldexp(dy,  -ex);
    dz  = std::ldexp(dz,  -ex);
    tol = std::ldexp(tol, -ex);
    return (dx*dx + dy*dy + dz*dz <= tol*tol);
}


/**
<code>template &lt;typename T&gt; double  ProportionVector(TVector&lt;T&gt; v1, TVector&lt;T&gt; v2, T&amp; t)</code>

ベクトルv1, v2が一直線上にあるかどうかをチェックする．@n
v1 = c*v2 の cを返す. tには cの誤差が入る．

c は射影係数 c = (v1・v2)/||v2||^2 とし，残差 v1 - c*v2 のユークリッドノルムが
トレランス Max(v1.t + |c|*v2.t, Zero_Eps) 以下（境界を含む）の場合に比例すると判定する．@n
残差はトレランスによる成分スナップ（operator - の |成分|<t の成分を 0 にする処理）をせずに，元の座標から計算する．
ノルムはキャッシュ（n）ではなく座標から計算する．@n
この判定は「射影係数 c で比例条件を満たすか」であり，「誤差内で比例する真値と何らかの c が存在するか」の判定ではない．@n
c の誤差 t は (v1.t + |c|*v2.t)/(||v2|| - v2.t)．中間の積は仮数と指数に分けて計算し，正の上界は 0 にしない．
返す c が丸められた場合（例えば c が double の非正規化数の範囲で 0 になる場合）は，返す c で残差を判定する．誤差球内の真値が同じ比例係数で比例すると仮定したときの c の誤差の上界であり，
任意の摂動後の（平行でない）ベクトルの射影係数の誤差ではない．
@n
c と残差は浮動小数点の丸め誤差を含む（トレランスとは別）．トレランスと Zero_Eps がともに 0 の場合は，
丸め誤差なしに c と c*v2 が求まる比例（例えば (2,2,0) と (1,1,0)，(2^-650,0,0) と (2^-450,0,0)）だけが比例と判定される．

@param  v1, v2  座標とトレランスは有限で，トレランスは非負であること．
@param  t       c の誤差が入る．失敗の場合は 0．

@return 成功の場合は比例係数 c（double．v1 ≒ c*v2）．
@retval -HUGE_VALF  v1 と v2 が比例しない．または c を一意に決められない．このとき t は 0．
@n                  c を一意に決められないのは，v2 がトレランス内で零ベクトルの場合（||v2|| <= v2.t，||v2|| < Zero_Eps．v1 も零ベクトルの場合を含む），
@n                  座標又はトレランスが非有限の場合，トレランスが負の場合，
@n                  ノルム又は c が double の範囲を超える場合，誤差 t が有限でない場合．
@n                  c は double で返すが，c 又は誤差が T の範囲を超える場合も失敗とする（T が float の場合）．
@n                  Zero_Eps が負又は NaN の場合は 0 として扱う（+Inf の場合は常に失敗する）．
@attention 零ベクトルどうしの組合せは比例係数が決まらないので，-HUGE_VALF を返す．
           点の一致（零ベクトル）を判定する必要がある場合は，呼出し側でこの関数を呼ぶ前に判定すること（IsAtLine() 参照）．
*/
template <typename T> double  ProportionVector(TVector<T> v1, TVector<T> v2, T& t)
{
    t = (T)0.0;

    double x1 = (double)v1.x, y1 = (double)v1.y, z1 = (double)v1.z, t1 = (double)v1.t;
    double x2 = (double)v2.x, y2 = (double)v2.y, z2 = (double)v2.z, t2 = (double)v2.t;
    // 座標とトレランスは有限で，トレランスは非負であること（トレランスが Inf だと何でも比例と判定される）．
    if (!std::isfinite(x1) || !std::isfinite(y1) || !std::isfinite(z1) || !std::isfinite(t1) ||
        !std::isfinite(x2) || !std::isfinite(y2) || !std::isfinite(z2) || !std::isfinite(t2)) return -HUGE_VALF;
    if (t1<0.0 || t2<0.0) return -HUGE_VALF;

    double eps = Zero_Eps;
    if (!(eps>0.0)) eps = 0.0;      // 負又は NaN は 0 として扱う

    // ノルムは座標から計算する（キャッシュ n と座標の不一致に依存しない）．
    double n1 = VectorNorm3(x1, y1, z1);
    double n2 = VectorNorm3(x2, y2, z2);
    if (!std::isfinite(n1) || !std::isfinite(n2)) return -HUGE_VALF;

    // v2 がトレランス内で零ベクトルの場合（誤差球が原点を含む場合）は c を一意に決められない（c の誤差が有限にならない）．
    if (!(n2>t2) || !(n2>=eps) || !(n2>0.0)) return -HUGE_VALF;

    // 射影係数と残差は，v1 と v2 をそれぞれ最大成分の 2のべき乗でスケーリングしてから計算する（スケーリングは誤差を生じない）．
    // 分母の二乗和はノルムの二乗から再構成せず，座標から計算する．中間の積・比が表現できなくても，c が表現できれば求まる．
    //   v1 = 2^e1 * a,  v2 = 2^e2 * b,  q = (a・b)/(b・b),  c = q * 2^(e1-e2),  v1 - c*v2 = 2^e1 * (a - q*b)
    double m1 = Max(Xabs(x1), Max(Xabs(y1), Xabs(z1)));
    double m2 = Max(Xabs(x2), Max(Xabs(y2), Xabs(z2)));     // n2>0 なので m2>0
    int e1 = 0, e2 = 0;
    if (m1>0.0) std::frexp(m1, &e1);
    std::frexp(m2, &e2);
    double ax = std::ldexp(x1, -e1), ay = std::ldexp(y1, -e1), az = std::ldexp(z1, -e1);
    double bx = std::ldexp(x2, -e2), by = std::ldexp(y2, -e2), bz = std::ldexp(z2, -e2);
    double bb = bx*bx + by*by + bz*bz;                               // 0.25 以上 3 未満
    double qq = (ax*bx + ay*by + az*bz)/bb;                          // |qq| は 12 未満
    double cc = std::ldexp(qq, e1 - e2);
    if (!std::isfinite(cc)) return -HUGE_VALF;                       // c が double の範囲を超える
    // c は double で返すが，誤差 t と同じく T の範囲を超える場合は失敗とする（従来と同じ．T が double の場合は常に範囲内）．
    if (Xabs(cc)>(double)(std::numeric_limits<T>::max)()) return -HUGE_VALF;
    // 実際に返す c（非正規化数への丸めや 0 への丸めを含む）で残差と誤差を計算する．
    // c を 2^(e2-e1) 倍して戻すのは誤差なし（|qq| は 12 未満なのでオーバーフローしない）．
    qq = std::ldexp(cc, e2 - e1);

    // 比例の判定．残差 v1 - c*v2 を成分スナップせずに計算し，ユークリッドノルムをトレランスと比べる（境界を含む）．
    // 残差，トレランス (v1.t + |c|*v2.t)，Zero_Eps を 2^-e1 倍して比べる．トレランスがスケーリングで Inf になる場合は比例とする．
    double rx  = ax - qq*bx;
    double ry  = ay - qq*by;
    double rz  = az - qq*bz;
    double tol = std::ldexp(t1, -e1) + Xabs(qq)*std::ldexp(t2, -e2);
    double flr = std::ldexp(eps, -e1);
    double lim = Max(tol, flr);
    if (!std::isinf(lim) && !_TVectorWithin(rx, ry, rz, lim)) return -HUGE_VALF;     // 比例しない

    // 誤差．公称の射影係数 c に対し，誤差球内の真値が同じ比例係数で比例すると仮定したときの上界
    // (v1.t + |c|*v2.t)/(||v2|| - v2.t)．||v2||>v2.t は上で確かめている．有限で T の範囲内の場合だけ t に入れる．
    // 分子の各項と分母を仮数と指数に分けて計算する（中間の積のアンダーフロー・オーバーフローで誤差を 0 や Inf にしない）．
    //   分母 ||v2|| - v2.t = 2^e2 * (sqrt(b・b) - v2.t*2^-e2)，分子 v1.t + |c|*v2.t = v1.t + |qq|*v2.t*2^(e1-e2)
    //   通常の範囲（||v2|| と結果が min()/epsilon() 以上の有限の値）では単純な式で計算する（速度と値を変えない）．
    const double lo = (std::numeric_limits<double>::min)()/std::numeric_limits<double>::epsilon();
    double et = (t1 + Xabs(cc)*t2)/(n2 - t2);
    if (!(n2>=lo && std::isfinite(et) && et>=lo)) {
    double ds = std::sqrt(bb) - std::ldexp(t2, -e2);
    if (!(ds>0.0)) return -HUGE_VALF;
    int    k1 = 0, k2 = 0;
    double f1 = std::frexp(t1, &k1), f2 = std::frexp(t2, &k2);
    double em[2] = { f1/ds, Xabs(qq)*f2/ds };
    int    ek[2] = { k1 - e2, k2 + e1 - e2 - e2 };
    et = _TVectorScaledSum(em, ek, 2);                                // 正の上界は 0 にしない
    }
    if (!std::isfinite(et) || et>(double)(std::numeric_limits<T>::max)()) return -HUGE_VALF;
    t = _TVectorErrorToT<T>(et);
    return cc;
}



//////////////////////////////////////////////////////////////////////////////////////////
// オペレータ

template<typename T> inline TVector<T> operator - (const TVector<T> a)
{ return TVector<T>(-a.x, -a.y, -a.z, a.t, a.n); }


/**
成分スナップの移動量 s をトレランス tt に加える（範囲外の変換をしない）．
浮動小数点型：T の範囲を超えれば +Inf．整数型：T の最大値で飽和する（切り捨ては従来どおり）．
*/
template<typename T> inline T _TVectorAddSnapT(T tt, double s, const std::false_type&)
{
    if (s==0.0) return tt;
    return _TVectorErrorToT<T>((double)tt + s);
}

template<typename T> inline T _TVectorAddSnapT(T tt, double s, const std::true_type&)
{
    if (s==0.0) return tt;
    long double v = (long double)tt + (long double)s;
    if (!(v < std::ldexp((long double)1.0, std::numeric_limits<T>::digits))) return (std::numeric_limits<T>::max)();
    return (T)v;
}

template<typename T> inline T _TVectorAddSnapT(T tt, double s)
{ return _TVectorAddSnapT(tt, s, std::integral_constant<bool, std::numeric_limits<T>::is_integer>()); }


template<typename T> inline TVector<T> operator + (const TVector<T> a, const TVector<T> b)
{ 
    T  xx = a.x + b.x;
    T  yy = a.y + b.y;
    T  zz = a.z + b.z;
    T  tt = a.t + b.t;
    // 成分スナップで公称値を動かした距離をトレランスに加える
    T  sx = (Xabs(xx)<tt) ? xx : (T)0.0;
    T  sy = (Xabs(yy)<tt) ? yy : (T)0.0;
    T  sz = (Xabs(zz)<tt) ? zz : (T)0.0;
    if (Xabs(xx)<tt) xx = (T)0.0;
    if (Xabs(yy)<tt) yy = (T)0.0;
    if (Xabs(zz)<tt) zz = (T)0.0;
    return TVector<T>(xx, yy, zz, _TVectorAddSnapT(tt, VectorNorm3(sx, sy, sz)));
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
    // 成分スナップで公称値を動かした距離をトレランスに加える
    T  sx = (Xabs(xx)<tt) ? xx : (T)0.0;
    T  sy = (Xabs(yy)<tt) ? yy : (T)0.0;
    T  sz = (Xabs(zz)<tt) ? zz : (T)0.0;
    if (Xabs(xx)<tt) xx = (T)0.0;
    if (Xabs(yy)<tt) yy = (T)0.0;
    if (Xabs(zz)<tt) zz = (T)0.0;
    return TVector<T>(xx, yy, zz, _TVectorAddSnapT(tt, VectorNorm3(sx, sy, sz)));
}


template<typename T, typename R> inline TVector<T> operator - (const R d, const TVector<T> a)
{ return TVector<T>((T)d-a.x, (T)d-a.y, (T)d-a.z, a.t);}


template<typename T, typename R> inline TVector<T> operator - (const TVector<T> a, const R d)
{ return TVector<T>(a.x-(T)d, a.y-(T)d, a.z-(T)d, a.t);}


/**
<code>template&lt;typename T, typename R&gt; struct TVectorExactConversion</code>

R の値（座標とトレランス）を T に正確に変換できる（狭窄変換にならない）か．@n
整数→整数：R の値の範囲が T に含まれる（符号付き→符号なしは不可）．整数→浮動小数点：R の桁数が T の仮数の桁数以下．
浮動小数点→浮動小数点：仮数の桁数と指数の範囲が T に含まれる．浮動小数点→整数：不可．
*/
template<typename T, typename R> struct TVectorExactConversion
{
    static const bool value =
        std::numeric_limits<R>::is_integer ?
            ((std::numeric_limits<T>::is_integer ?
                (std::numeric_limits<R>::digits<=std::numeric_limits<T>::digits && (!std::numeric_limits<R>::is_signed || std::numeric_limits<T>::is_signed)) :
                (std::numeric_limits<R>::digits<=std::numeric_limits<T>::digits))) :
            (!std::numeric_limits<T>::is_integer &&
                std::numeric_limits<R>::digits<=std::numeric_limits<T>::digits &&
                std::numeric_limits<R>::max_exponent<=std::numeric_limits<T>::max_exponent &&
                std::numeric_limits<R>::min_exponent>=std::numeric_limits<T>::min_exponent);
};


/**
TVector の累積代入．+ / - と同じ演算（トレランスの和，成分スナップ）を行う．@n
Vector<T> の operator += / -= は TVector のトレランスを更新しないので，TVector 用に定義する．
戻り値は Vector<T> の operator += / -= と同じく値（代入後のコピー）．@n
異なる型 R との累積代入は，R から T へ正確に変換できる場合（TVectorExactConversion）だけ使用できる（コンパイル時に検査する）．
トレランスが変換で小さくなることや，NaN・範囲外の浮動小数点の値の整数への変換を避けるため．
*/
template<typename T> inline TVector<T> operator += (TVector<T>& a, const TVector<T> b)
{ a = a + b; return a; }


template<typename T, typename R> inline TVector<T> operator += (TVector<T>& a, const TVector<R> b)
{
    static_assert(TVectorExactConversion<T, R>::value, "TVector: += with a type that cannot be converted exactly");
    a = a + TVector<T>((T)b.x, (T)b.y, (T)b.z, (T)b.t);
    return a;
}


template<typename T> inline TVector<T> operator -= (TVector<T>& a, const TVector<T> b)
{ a = a - b; return a; }


template<typename T, typename R> inline TVector<T> operator -= (TVector<T>& a, const TVector<R> b)
{
    static_assert(TVectorExactConversion<T, R>::value, "TVector: -= with a type that cannot be converted exactly");
    a = a - TVector<T>((T)b.x, (T)b.y, (T)b.z, (T)b.t);
    return a;
}


template<typename T, typename R> inline TVector<T> operator * (const R d, const TVector<T> a)
{ return TVector<T>(a.x*(T)d, a.y*(T)d, a.z*(T)d, a.t*Xabs((T)d));}


template<typename T, typename R> inline TVector<T> operator * (const TVector<T> a, const R d)
{ return TVector<T>(a.x*(T)d, a.y*(T)d, a.z*(T)d, a.t*Xabs((T)d));}


/// operator / の浮動小数点型の処理．
template<typename T, typename R> inline TVector<T> _TVectorDivScalar(const TVector<T>& a, const R d, const std::false_type&)
{
    const T qnan = std::numeric_limits<T>::quiet_NaN();
    if (!_TVectorFloatInRange<T>(d, std::integral_constant<bool, std::numeric_limits<R>::is_integer>())) return TVector<T>(qnan, qnan, qnan, qnan);
    T dd = (T)d;
    T xx = a.x/dd, yy = a.y/dd, zz = a.z/dd;
    double ad = Xabs((double)dd), ta = (double)a.t;
    double tt;
    if (!std::isfinite(ad) || ad==0.0 || !std::isfinite(ta) || ta<0.0 || !std::isfinite(xx) || !std::isfinite(yy) || !std::isfinite(zz)) {
        tt = std::numeric_limits<double>::quiet_NaN();
    }
    else if (ta==0.0) tt = 0.0;
    else {
        int k1, k2;
        double m1 = std::frexp(ta, &k1), m2 = std::frexp(ad, &k2);
        tt = std::ldexp(m1/m2, k1 - k2);
        if (tt==0.0) tt = std::numeric_limits<double>::denorm_min();
    }
    return TVector<T>(xx, yy, zz, _TVectorErrorToT<T>(tt));
}

/// 除数 d（型 R）を整数型 T に変換できるか（範囲外の変換をしない）．浮動小数点の d は切り捨てた値で判定する．
template<typename T, typename R> inline bool _TVectorDivisorInRange(R d, const std::false_type&)    // R は浮動小数点型
{
    if (!std::isfinite(d)) return false;
    long double lim = std::ldexp((long double)1.0, std::numeric_limits<T>::digits);    // 2のべき乗なので long double で厳密
    long double v   = (long double)d;
    if (std::numeric_limits<T>::is_signed) return v>-lim-1.0L && v<lim;                 // 切り捨てて [-2^digits, 2^digits-1]
    return v>-1.0L && v<lim;
}

template<typename T, typename R> inline bool _TVectorDivisorInRange(R d, const std::true_type&)     // R は整数型
{
    if (std::numeric_limits<R>::is_signed && d<(R)0) {
        if (!std::numeric_limits<T>::is_signed) return false;
        return (long long)d >= (long long)(std::numeric_limits<T>::min)();
    }
    return (unsigned long long)d <= (unsigned long long)(std::numeric_limits<T>::max)();
}

/// operator / の整数型の処理．
template<typename T, typename R> inline TVector<T> _TVectorDivScalar(const TVector<T>& a, const R d, const std::true_type&)
{
    const T tmin = (std::numeric_limits<T>::min)(), tmax = (std::numeric_limits<T>::max)();
    const TVector<T> fail((T)0, (T)0, (T)0, tmax);
    if (!_TVectorDivisorInRange<T>(d, std::integral_constant<bool, std::numeric_limits<R>::is_integer>())) return fail;
    T dd = (T)d;
    if (dd==(T)0) return fail;
    if (std::numeric_limits<T>::is_signed && dd==(T)-1 && (a.x==tmin || a.y==tmin || a.z==tmin || a.t==tmin)) return fail;
    // a.t/|d|．符号付きの最小値の絶対値は表せないので別に扱う（|a.t| <= |最小値| なので商は 0 か，a.t が最小値なら -1）．
    T tt;
    if (std::numeric_limits<T>::is_signed && dd==tmin) tt = (a.t==tmin) ? (T)-1 : (T)0;
    else tt = a.t/((dd<(T)0) ? (T)(-dd) : dd);
    return TVector<T>(a.x/dd, a.y/dd, a.z/dd, tt);
}

/**
<code>template&lt;typename T, typename R&gt; inline TVector&lt;T&gt; operator / (const TVector&lt;T&gt; a, const R d)</code>

スカラーによる除算（エラーの契約を scalar / TVector と揃える）．@n
浮動小数点型：d が非有限，0，T の範囲外，又は a.t が負・非有限の場合はトレランスを NaN にする（成分は IEEE の除算のまま．d が範囲外なら NaN）．
公称値が T で表せない（±Inf）場合もトレランスは NaN．それ以外は a.t/|d|（T の最大値を超えれば +Inf，正の値が 0 になれば最小の正の値）．@n
整数型：d が T で表せない（浮動小数点の d は切り捨てた値が T の範囲外，又は非有限），d が 0（浮動小数点の d は切り捨てて 0），
又は符号付きの最小値 / -1（桁あふれ）の場合は失敗とし，零ベクトル，トレランスを T の最大値にする（従来は未定義動作）．
成功の場合は従来どおり整数の除算（0 方向への切り捨て）で，トレランスは a.t/|d|（d が符号付きの最小値でも桁あふれしない）．@n
整数型の失敗は「トレランスが T の最大値」で判定できる（成功でトレランスが T の最大値になるのは a.t が T の最大値で |d|=1 の場合だけ）．
呼出し側は，整数型の結果を使う前にトレランスを確かめること．整数型の演算の契約の全体は未確定（今後整理する）．
*/
template<typename T, typename R> inline TVector<T> operator / (const TVector<T> a, const R d)
{ return _TVectorDivScalar(a, d, std::integral_constant<bool, std::numeric_limits<T>::is_integer>()); }


/// 浮動小数点の値 v を浮動小数点型 T に変換できるか（範囲外の有限値の変換は未定義動作なので，変換の前に確かめる）．
template<typename T, typename R> inline bool _TVectorFloatInRange(R v, const std::false_type&)
{
    if (!std::isfinite(v)) return true;     // NaN と ±Inf は変換できる
    return (long double)Xabs(v) <= (long double)(std::numeric_limits<T>::max)();
}


/// 整数の値は浮動小数点型に変換できる（丸めは生じ得る）．
template<typename T, typename R> inline bool _TVectorFloatInRange(R, const std::true_type&) { return true; }


/**
<code>template&lt;typename T&gt; inline T _TVectorErrorToT(double e)</code>

double で求めた誤差上界 e を浮動小数点型 T に変換する．@n
NaN と +Inf はそのまま．T の最大値を超える場合は +Inf．正の値が T で 0 になる場合は T の最小の正の値（非正規化数）にする（0 は上界ではないため）．
*/
template<typename T> inline T _TVectorErrorToT(double e)
{
    if (std::isnan(e)) return std::numeric_limits<T>::quiet_NaN();
    if (e>(double)(std::numeric_limits<T>::max)()) return std::numeric_limits<T>::infinity();
    T r = (T)e;
    if (e>0.0 && r==(T)0) r = std::numeric_limits<T>::denorm_min();
    return r;
}


/**
<code>template&lt;typename T, typename R&gt; inline TVector&lt;T&gt; operator / (const R d, const TVector&lt;T&gt; a)</code>

成分ごとの逆数演算 (d/a.x, d/a.y, d/a.z)．浮動小数点型の T だけで使用できる．@n
a の誤差（ユークリッドノルム）が a.t 以下なら各成分の誤差も a.t 以下なので，|a_i|>a.t のとき
成分 i の誤差は |d|*a.t/(|a_i|*(|a_i|-a.t)) 以下となる．結果のトレランスはこれらのユークリッドノルム（保守的な上界）．@n
この上界は幾何的なもので，浮動小数点の丸め誤差は含まない．中間の積・商は指数と仮数に分けて計算するので，
中間値がオーバーフロー／アンダーフローしても，上界が表現できれば求まる．

結果のトレランスの意味（判定はこの順）．
<ul>
<li>NaN（無効）：a の座標，a.t 又は d が非有限，a.t が負，又は d が T の範囲外．</li>
<li>+Inf（誤差が有界でない）：いずれかの成分で |a_i|<=a.t（a_i=0 を含む）．真値の a_i が 0 になり得る．</li>
<li>NaN（無効）：公称値 d/a_i が T で表せない（オーバーフローして ±Inf になる）．</li>
<li>0：a.t=0 又は d=0．</li>
<li>+Inf（T で表せない）：上界が T の最大値を超える．</li>
<li>それ以外は上界．上界が T で 0 になる場合は T の最小の正の値にする．</li>
</ul>

成分の値は IEEE の除算のまま（微小値や 0 には置き換えない）．
*/
template<typename T, typename R> inline TVector<T> operator / (const R d, const TVector<T> a)
{
    static_assert(!std::numeric_limits<T>::is_integer, "TVector: scalar / TVector is defined only for floating point types");

    const T  qnan = std::numeric_limits<T>::quiet_NaN();
    if (!_TVectorFloatInRange<T>(d, std::integral_constant<bool, std::numeric_limits<R>::is_integer>())) {
        return TVector<T>(qnan, qnan, qnan, qnan);
    }

    T  dd = (T)d;
    T  xx = dd/a.x;
    T  yy = dd/a.y;
    T  zz = dd/a.z;

    double ad = Xabs((double)dd);
    double ta = (double)a.t;
    double aa[3] = { Xabs((double)a.x), Xabs((double)a.y), Xabs((double)a.z) };
    double tt;
    if (!std::isfinite(ad) || !std::isfinite(aa[0]) || !std::isfinite(aa[1]) || !std::isfinite(aa[2]) || !std::isfinite(ta) || ta<0.0) {
        tt = std::numeric_limits<double>::quiet_NaN();
    }
    else if (aa[0]<=ta || aa[1]<=ta || aa[2]<=ta) {
        tt = std::numeric_limits<double>::infinity();
    }
    else if (!std::isfinite(xx) || !std::isfinite(yy) || !std::isfinite(zz)) {
        tt = std::numeric_limits<double>::quiet_NaN();
    }
    else if (ta==0.0 || ad==0.0) {
        tt = 0.0;
    }
    else {
        // e_i = ad*ta/(a_i*(a_i-ta)) を仮数 m_i と指数 k_i に分けて求め（m_i は 0.25 より大きく 4 未満），ユークリッドノルムを計算する．
        int    ka, kt, kx, kd, kk[3];
        double ma = std::frexp(ad, &ka);
        double mt = std::frexp(ta, &kt);
        double mm[3];
        for (int i=0; i<3; i++) {
            double mx = std::frexp(aa[i], &kx);
            double md = std::frexp(aa[i]-ta, &kd);
            mm[i] = (ma*mt)/(mx*md);
            kk[i] = ka + kt - kx - kd;
        }
        int km = Max(kk[0], Max(kk[1], kk[2]));
        double sx = std::ldexp(mm[0], kk[0]-km);
        double sy = std::ldexp(mm[1], kk[1]-km);
        double sz = std::ldexp(mm[2], kk[2]-km);
        tt = std::ldexp(std::sqrt(sx*sx + sy*sy + sz*sz), km);
        if (tt==0.0) tt = std::numeric_limits<double>::denorm_min();      // 正の上界が double で 0 になる場合
    }
    return TVector<T>(xx, yy, zz, _TVectorErrorToT<T>(tt));
}


/// 浮動小数点型の近接判定
template <typename T> inline bool _TVectorNear(const TVector<T>& v1, const TVector<T>& v2, const std::false_type&)
{
    T x1 = v1.x, y1 = v1.y, z1 = v1.z, t1 = v1.t;
    T x2 = v2.x, y2 = v2.y, z2 = v2.z, t2 = v2.t;
    if (!std::isfinite(x1) || !std::isfinite(y1) || !std::isfinite(z1) || !std::isfinite(t1) ||
        !std::isfinite(x2) || !std::isfinite(y2) || !std::isfinite(z2) || !std::isfinite(t2)) return false;
    if (t1<(T)0 || t2<(T)0) return false;

    T dx = x1 - x2;
    T dy = y1 - y2;
    T dz = z1 - z2;
    T ts = t1 + t2;
    if (!std::isfinite(dx) || !std::isfinite(dy) || !std::isfinite(dz) || !std::isfinite(ts)) {
        // 差又は和がオーバーフローする場合は全体を 1/2 にして比べる（1/2 にすればオーバーフローしない）．
        T hf = (T)0.5;
        dx = x1*hf - x2*hf;
        dy = y1*hf - y2*hf;
        dz = z1*hf - z2*hf;
        ts = t1*hf + t2*hf;
    }
    return _TVectorWithin(dx, dy, dz, ts);
}


/// 負かどうか（符号なし型では比較しない．-Wtype-limits の警告を避ける）
template <typename T> inline bool _TVectorIsNegative(T v, const std::true_type&)  { return v<(T)0; }
template <typename T> inline bool _TVectorIsNegative(T,   const std::false_type&) { return false; }


/// 整数型の近接判定．差とトレランスの和は対応する符号なし型で正確に求める（符号付きオーバーフローをしない）．
template <typename T> inline bool _TVectorNear(const TVector<T>& v1, const TVector<T>& v2, const std::true_type&)
{
    typedef typename std::make_unsigned<T>::type  U;

    if (_TVectorIsNegative(v1.t, std::integral_constant<bool, std::numeric_limits<T>::is_signed>()) ||
        _TVectorIsNegative(v2.t, std::integral_constant<bool, std::numeric_limits<T>::is_signed>())) return false;
    U dx = (v1.x>=v2.x) ? (U)((U)v1.x - (U)v2.x) : (U)((U)v2.x - (U)v1.x);
    U dy = (v1.y>=v2.y) ? (U)((U)v1.y - (U)v2.y) : (U)((U)v2.y - (U)v1.y);
    U dz = (v1.z>=v2.z) ? (U)((U)v1.z - (U)v2.z) : (U)((U)v2.z - (U)v1.z);
    U t1 = (U)v1.t, t2 = (U)v2.t;
    bool sat = (t1 > (std::numeric_limits<U>::max)() - t2);          // 和が U で表せない（符号なし型の場合だけ起こる）
    U ts = sat ? (std::numeric_limits<U>::max)() : (U)(t1 + t2);

    // 正確に判定できる場合
    if (dx==0 && dy==0 && dz==0) return true;                       // 完全一致（トレランス 0 でも）
    if (!sat && (dx>ts || dy>ts || dz>ts)) return false;            // 1成分だけでもトレランスの和を超える
    int nz = (dx!=0) + (dy!=0) + (dz!=0);
    if (nz==1 && !sat) return true;                                 // 1成分だけ異なり，それがトレランスの和以下

    // それ以外は long double（MSVC では double）で判定する．境界付近は浮動小数点の精度に依存する．
    long double ld = sat ? (long double)t1 + (long double)t2 : (long double)ts;
    return _TVectorWithin((long double)dx, (long double)dy, (long double)dz, ld);
}


/**
<code>template &lt;typename T&gt; inline bool operator == (const TVector&lt;T&gt; v1, const TVector&lt;T&gt; v2)</code>

近接判定．v1 と v2 の距離（ユークリッド）がトレランスの和 v1.t + v2.t 以下（境界を含む）なら true．@n
浮動小数点型：二乗のオーバーフロー／アンダーフローを避けるため，2のべき乗でスケーリングして比べる．
座標又はトレランスが非有限，又はトレランスが負の場合は false．@n
整数型：差とトレランスの和を符号なし型で正確に求める．完全一致，1成分だけの差，いずれかの成分の差がトレランスの和を超える場合は
整数のまま正確に判定する．それ以外（2成分以上が異なる境界付近）は long double の精度（MSVC では double．2^53 を超える値では丸めが生じる）で判定する．
トレランスが負の場合は false．@n
!= は == の否定．
@attention 近接判定なので推移律は成り立たない（数学的な同値関係ではない）．
*/
template <typename T> inline bool operator == (const TVector<T> v1, const TVector<T> v2)
{
    return _TVectorNear(v1, v2, std::integral_constant<bool, std::numeric_limits<T>::is_integer>());
}


template <typename T> inline bool operator != (const TVector<T> v1, const TVector<T> v2)
{ return !(v1==v2); }


/// _TVectorMultiToleranceT() の誤差の上界を double で計算する．
template<typename T> inline double _TVectorMultiToleranceD(const TVector<T>& a, const TVector<T>& b)
{
    double ta = (double)a.t, tb = (double)b.t;
    double ax = (double)a.x, ay = (double)a.y, az = (double)a.z, bx = (double)b.x, by = (double)b.y, bz = (double)b.z;
    if (!std::isfinite(ta) || !std::isfinite(tb) || ta<0.0 || tb<0.0 ||
        !std::isfinite(ax) || !std::isfinite(ay) || !std::isfinite(az) || !std::isfinite(bx) || !std::isfinite(by) || !std::isfinite(bz)) {
        return std::numeric_limits<double>::quiet_NaN();
    }
    // 通常の範囲（ノルムとトレランスが 0 又は min()/epsilon() 以上の有限の値で，結果が有限で min()/epsilon() 以上）では
    // 単純な式で計算する（速度と値を変えない）．それ以外は仮数と指数に分けて計算する．
    const double lo = (std::numeric_limits<double>::min)()/std::numeric_limits<double>::epsilon();
    double na = VectorNorm3(ax, ay, az), nb = VectorNorm3(bx, by, bz);
    if (std::isfinite(na) && std::isfinite(nb) && (na==0.0 || na>=lo) && (nb==0.0 || nb>=lo) && (ta==0.0 || ta>=lo) && (tb==0.0 || tb>=lo)) {
        double rr = na*tb + nb*ta + ta*tb;
        if (std::isfinite(rr) && rr>=lo) return rr;
    }
    int    ea = 0, eb = 0, ka = 0, kb = 0;
    double sa = _TVectorScaledNorm3(ax, ay, az, ea);       // ||a|| = sa*2^ea
    double sb = _TVectorScaledNorm3(bx, by, bz, eb);
    double fa = std::frexp(ta, &ka), fb = std::frexp(tb, &kb);
    double em[3] = { sa*fb, sb*fa, fa*fb };
    int    ek[3] = { ea + kb, eb + ka, ka + kb };
    return _TVectorScaledSum(em, ek, 3);
}

template<typename T> inline T _TVectorMultiToleranceT(const TVector<T>& a, const TVector<T>& b, const std::false_type&)
{ return _TVectorErrorToT<T>(_TVectorMultiToleranceD(a, b)); }

template<typename T> inline T _TVectorMultiToleranceT(const TVector<T>& a, const TVector<T>& b, const std::true_type&)
{
    // 整数型：範囲外（NaN を含む）は T の最大値で飽和する（範囲外の浮動小数点から整数への変換をしない）．整数型の演算の契約は未確定．
    double e = _TVectorMultiToleranceD(a, b);
    if (!(e < std::ldexp(1.0, std::numeric_limits<T>::digits))) return (std::numeric_limits<T>::max)();
    return (T)e;
}

/**
<code>template&lt;typename T&gt; inline T _TVectorMultiToleranceT(const TVector&lt;T&gt;&amp; a, const TVector&lt;T&gt;&amp; b)</code>

内積（符号付きスカラー）と外積（ベクトルのユークリッドノルム）の誤差の上界 ||a||*tb + ||b||*ta + ta*tb．@n
a, b の誤差のノルムがそれぞれ ta, tb 以下なら，どちらの誤差もこの値以下になる（幾何上の上界．浮動小数点の丸め誤差は含まない）．@n
ノルムはキャッシュ n ではなく座標から計算する．座標が非有限，トレランスが非有限・負の場合は NaN（無効）．@n
有限の座標のノルムが double の範囲を超える場合も，ノルムと誤差の積は仮数と指数に分けて計算する（結果が表現できれば Inf にしない．
誤差 0 の項は 0 で，Inf*0 を計算しない）．正の上界が 0 に丸められる場合は最小の正の値．@n
浮動小数点型：T の範囲を超える場合は +Inf．整数型：T の最大値で飽和する（NaN も T の最大値．切り捨ては従来どおり）．
*/
template<typename T> inline T _TVectorMultiToleranceT(const TVector<T>& a, const TVector<T>& b)
{ return _TVectorMultiToleranceT(a, b, std::integral_constant<bool, std::numeric_limits<T>::is_integer>()); }


/// Cross product  外積
template<typename T> inline TVector<T> operator ^ (const TVector<T> a, const TVector<T> b)
{
    T  xx = a.y*b.z - a.z*b.y;
    T  yy = a.z*b.x - a.x*b.z;
    T  zz = a.x*b.y - a.y*b.x;
    T  tt = _TVectorMultiToleranceT(a, b);       // 実座標のノルム，二次項を含む
    // 成分スナップで公称値を動かした距離をトレランスに加える
    T  sx = (Xabs(xx)<tt) ? xx : (T)0.0;
    T  sy = (Xabs(yy)<tt) ? yy : (T)0.0;
    T  sz = (Xabs(zz)<tt) ? zz : (T)0.0;
    if (Xabs(xx)<tt) xx = (T)0.0;
    if (Xabs(yy)<tt) yy = (T)0.0;
    if (Xabs(zz)<tt) zz = (T)0.0;
    return TVector<T>(xx, yy, zz, _TVectorAddSnapT(tt, VectorNorm3(sx, sy, sz)));
}


/// Dot product    内積
template<typename T> inline T operator * (const TVector<T> a, const TVector<T> b)
{ return  (T)(a.x*b.x + a.y*b.y + a.z*b.z);}


/// 内積の誤差
template<typename T> inline T TVectorMultiTolerance(TVector<T> a, TVector<T> b) 
{ return  _TVectorMultiToleranceT(a, b); }



}       // namespace


#endif

