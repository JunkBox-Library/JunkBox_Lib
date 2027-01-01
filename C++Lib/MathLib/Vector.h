#ifndef  __JBXL_CPP_VECTOR_H_
#define  __JBXL_CPP_VECTOR_H_

/**
@brief    3次元ベクトル Vector，4次元ベクトル Vector4，UV 座標 UVMap，領域の範囲 RBound などのテンプレートクラスと演算
@file     Vector.h
@author   Fumi.Iseki (C)

内積，外積，正規化，距離，角度，多角形の法線，B スプライン補間の関数も含む．
*/


/*
template <typename T=double> class DllExport Vector     // ３次元ベクトルの定義
template <typename T=double> class DllExport Vector4    // ４次元ベクトルの定義
template <typename T=double> class DllExport UVMap      // ２次元ベクトルの定義, パラメトリック曲面用
template <typename T=int> class DllExport PCoordinate   // 多角形の座標の値を格納するクラス

template <typename T=int> class DllExport RBound        // 境界構造体
template <typename T> inline bool disJunctBounds(RBound<T> b1, RBound<T> b2);

template <typename T> inline double VectorAngle(Vector<T> a, Vector<T> b)
template <typename T> inline Vector<T> NewellMethod(Vector<T> v1, Vector<T> v2, Vector<T> v3)
template <typename T> inline Vector<T> BSplineInterp4(Vector<T> p0, Vector<T> p1, double t)
*/


#include "tools++.h"
#include <math.h>
#include <cmath>
#include <limits>
#include <type_traits>
#include <new>
#include <stdint.h>
#include "Tolerance.h"


//
namespace  jbxl {


#define  VECTOR     Vector
#define  VECTOR4    Vector4
#define  VECTOR2    UVMap
#define  Vector2    UVMap
#define  UVMAP      UVMap


#define  BOUNDARY_BLANK 5       ///< 境界 RBound<T> の余白


/////////////////////////////////////////////////////////////////////////////////////////////////////////////
// ノルムの計算
//

/**
inline double ScaledNorm3(double x, double y, double z)

3要素のユークリッドノルムを，2のべき乗でスケーリングして計算する（二乗のオーバーフロー／アンダーフローを避ける）．@n
2のべき乗のスケーリングは（非正規化数にならない限り）誤差を生じない．

@retval NaN   要素に NaN がある．
@retval +Inf  要素に ±Inf がある，又はノルムが double の範囲を超える．
*/
inline double ScaledNorm3(double x, double y, double z)
{
    double ax = std::fabs(x);
    double ay = std::fabs(y);
    double az = std::fabs(z);
    if (std::isnan(ax) || std::isnan(ay) || std::isnan(az)) return std::numeric_limits<double>::quiet_NaN();

    double mx = Max(ax, Max(ay, az));
    if (mx==0.0) return 0.0;
    if (std::isinf(mx)) return mx;

    int ex = 0;
    std::frexp(mx, &ex);
    ax = std::ldexp(ax, -ex);
    ay = std::ldexp(ay, -ex);
    az = std::ldexp(az, -ex);
    return std::ldexp(std::sqrt(ax*ax + ay*ay + az*az), ex);
}


/// 整数型（二乗の符号付きオーバーフローを避けるため double で計算する）
template <typename T> inline double _VectorNorm3(T x, T y, T z, const std::true_type&)
{
    double dx = (double)x;
    double dy = (double)y;
    double dz = (double)z;
    return std::sqrt(dx*dx + dy*dy + dz*dz);
}


/// 浮動小数点型
template <typename T> inline double _VectorNorm3(T x, T y, T z, const std::false_type&)
{
    T ss = x*x + y*y + z*z;
    if (std::isfinite((double)ss) && ss>=(std::numeric_limits<T>::min)()/std::numeric_limits<T>::epsilon()) {
        return (double)sqrt(ss);
    }
    if (x==(T)0 && y==(T)0 && z==(T)0) return 0.0;
    return ScaledNorm3((double)x, (double)y, (double)z);
}


/**
<code>template &lt;typename T&gt; inline double VectorNorm3(T x, T y, T z)</code>

3次元ベクトル (x, y, z) のユークリッドノルム．@n
浮動小数点型では，二乗和が有限で十分に大きい（アンダーフローの影響がない）場合は従来と同じ sqrt(x*x + y*y + z*z) を T で計算する．
それ以外（二乗和のオーバーフロー又はアンダーフロー）の場合は ScaledNorm3() で計算する．@n
整数型では，二乗の符号付きオーバーフローを避けるため double で計算する（オーバーフローがない範囲では従来と同じ値）．
*/
template <typename T> inline double VectorNorm3(T x, T y, T z)
{
    return _VectorNorm3(x, y, z, std::integral_constant<bool, std::numeric_limits<T>::is_integer>());
}


/**
inline double ScaledNorm4(double x, double y, double z, double t)

4要素のユークリッドノルムを，2のべき乗でスケーリングして計算する．ScaledNorm3() の 4要素版．

@retval NaN   要素に NaN がある．
@retval +Inf  要素に ±Inf がある，又はノルムが double の範囲を超える．
*/
inline double ScaledNorm4(double x, double y, double z, double t)
{
    double ax = std::fabs(x);
    double ay = std::fabs(y);
    double az = std::fabs(z);
    double at = std::fabs(t);
    if (std::isnan(ax) || std::isnan(ay) || std::isnan(az) || std::isnan(at)) return std::numeric_limits<double>::quiet_NaN();

    double mx = Max(Max(ax, ay), Max(az, at));
    if (mx==0.0) return 0.0;
    if (std::isinf(mx)) return mx;

    int ex = 0;
    std::frexp(mx, &ex);
    ax = std::ldexp(ax, -ex);
    ay = std::ldexp(ay, -ex);
    az = std::ldexp(az, -ex);
    at = std::ldexp(at, -ex);
    return std::ldexp(std::sqrt(ax*ax + ay*ay + az*az + at*at), ex);
}


/// 整数型（二乗の符号付きオーバーフローを避けるため double で計算する）
template <typename T> inline double _VectorNorm4(T x, T y, T z, T t, const std::true_type&)
{
    double dx = (double)x;
    double dy = (double)y;
    double dz = (double)z;
    double dt = (double)t;
    return std::sqrt(dx*dx + dy*dy + dz*dz + dt*dt);
}


/// 浮動小数点型
template <typename T> inline double _VectorNorm4(T x, T y, T z, T t, const std::false_type&)
{
    T ss = x*x + y*y + z*z + t*t;
    if (std::isfinite((double)ss) && ss>=(std::numeric_limits<T>::min)()/std::numeric_limits<T>::epsilon()) {
        return (double)sqrt(ss);
    }
    if (x==(T)0 && y==(T)0 && z==(T)0 && t==(T)0) return 0.0;
    return ScaledNorm4((double)x, (double)y, (double)z, (double)t);
}


/**
<code>template &lt;typename T&gt; inline double VectorNorm4(T x, T y, T z, T t)</code>

4次元ベクトル (x, y, z, t) のユークリッドノルム．VectorNorm3() の 4要素版．@n
浮動小数点型では，二乗和が有限で十分に大きい場合は従来と同じ sqrt(x*x + y*y + z*z + t*t) を T で計算し，
それ以外の場合は ScaledNorm4() で計算する．整数型では double で計算する．
*/
template <typename T> inline double VectorNorm4(T x, T y, T z, T t)
{
    return _VectorNorm4(x, y, z, t, std::integral_constant<bool, std::numeric_limits<T>::is_integer>());
}


/////////////////////////////////////////////////////////////////////////////////////////////////////////////
// same_vector() の補助関数
//

/// |a-b|．整数型は符号なし 64bit で正確に差を求めてから double にする（符号付きオーバーフロー，変換前の丸めによる桁落ちを避ける）．
/// 64bit を越える整数型は対象外．
template <typename T> inline double _VectorAbsDiff(T a, T b, const std::true_type&)
{
    unsigned long long d = (a>=b) ? (unsigned long long)a - (unsigned long long)b : (unsigned long long)b - (unsigned long long)a;
    return (double)d;
}

/// 浮動小数点型は double で差を求める（double 以下の型の値は double で表せる）．有限な値の差が double の範囲を越える場合は +Inf．
template <typename T> inline double _VectorAbsDiff(T a, T b, const std::false_type&)
{
    return std::fabs((double)a - (double)b);
}

template <typename T> inline double VectorAbsDiff(T a, T b)
{
    // 正確に扱える型だけを受け付ける．long double など double より精度・範囲の大きい型は，double への変換で
    // tol==0 の厳密一致や大きな値の差が失われるので対象外とする．
    static_assert(std::numeric_limits<T>::is_integer ? (std::numeric_limits<T>::digits<=64) :
                  (std::numeric_limits<T>::digits<=std::numeric_limits<double>::digits && std::numeric_limits<T>::max_exponent<=std::numeric_limits<double>::max_exponent),
                  "same_vector() supports integer types up to 64 bits and floating point types up to double");
    return _VectorAbsDiff(a, b, std::integral_constant<bool, std::numeric_limits<T>::is_integer>());
}

/// 座標が有限か（整数型は常に true）
template <typename T> inline bool VectorFiniteValue(T a)
{
    return std::numeric_limits<T>::is_integer || std::isfinite((double)a);
}

/**
inline bool _SameVectorDiff(const double* d, int n, double tol)

各座標の差の絶対値 d[0]〜d[n-1] から，距離が tol 以下かを判定する．@n
tol が 0 なら全ての差が 0 の場合だけ true．NaN の差，又は tol が NaN の場合は false．
距離と tol を同じ 2のべき乗 (最大の差の指数) でスケーリングして比べるので，二乗のオーバーフロー／アンダーフローと，
距離を元の桁に戻す際の丸め（非正規化数への丸めで tol に等しくなるなど）で誤判定しない．@n
スケーリングした距離は [0.5, sqrt(n)) にあり，スケーリングした tol は 0.5 以上（d[i]<=tol のため）なので，
2のべき乗のスケーリングは正確（tol が大きく double の範囲を越える場合は +Inf になり，正しく true）．
誤差は sqrt と二乗和の丸め (数 ulp) だけ．
*/
inline bool _SameVectorDiff(const double* d, int n, double tol)
{
    double mx = 0.0;
    for (int i=0; i<n; i++) {
        if (!(d[i]<=tol)) return false;     // NaN，+Inf (tol は有限) は false
        if (d[i]>mx) mx = d[i];
    }
    if (mx==0.0) return true;

    int ex = 0;
    std::frexp(mx, &ex);
    double ss = 0.0;
    for (int i=0; i<n; i++) {
        double a = std::ldexp(d[i], -ex);
        ss += a*a;
    }
    return std::sqrt(ss)<=std::ldexp(tol, -ex);     // 以前は ldexp(sqrt(ss), ex)<=tol で，元の桁に戻す際に丸められた
}


/**
<code>template &lt;typename T&gt; inline T _VectorRoundToT(double v)</code>

整数型の補間結果などを T に変換する．最も近い整数に丸め（0.5 は 0 から遠い方），T の範囲に飽和させる．NaN は 0．
浮動小数点型では (T)v と同じ．
*/
template <typename T> inline T _VectorRoundToT(double v, const std::true_type&)
{
    if (std::isnan(v)) return (T)0;
    if (v<=(double)std::numeric_limits<T>::lowest()) return std::numeric_limits<T>::lowest();
    if (v>=(double)(std::numeric_limits<T>::max)())   return (std::numeric_limits<T>::max)();
    double r = (v>=0.0) ? std::floor(v + 0.5) : std::ceil(v - 0.5);
    if (r<=(double)std::numeric_limits<T>::lowest()) return std::numeric_limits<T>::lowest();
    if (r>=(double)(std::numeric_limits<T>::max)())   return (std::numeric_limits<T>::max)();
    return (T)r;
}


template <typename T> inline T _VectorRoundToT(double v, const std::false_type&)
{
    return (T)v;
}


template <typename T> inline T _VectorRoundToT(double v)
{
    return _VectorRoundToT<T>(v, std::integral_constant<bool, std::numeric_limits<T>::is_integer>());
}


/////////////////////////////////////////////////////////////////////////////////////////////////////////////
// Vector
//

/**
<code>template &lt;typename T=double&gt; class Vector</code>

３次元ベクトルの定義

*/
template <typename T=double> class DllExport Vector
{
public:
    T x;
    T y;
    T z;

    double n;       ///< ノルム
    double c;       ///< 信頼度
    int    d;       ///< 汎用

public:
    Vector(T X=0, T Y=0, T Z=0, double N=0.0, double C=1.0, int D=0) { set(X, Y, Z, N, C, D);}
    virtual ~Vector(void) {}

    T     norm2(void) const { return (x*x + y*y + z*z);}   ///< 二乗ノルム．T で計算する（整数型ではオーバーフローに注意）．
    /// ノルムを計算して n に設定する．n はキャッシュなので，x, y, z を直接書き換えた場合は norm() で更新すること．
    double norm(void) { n = VectorNorm3(x, y, z); return n;}
    Vector<T> normalize(void);   ///< 自分を正規化し，その値を返す．正規化できない場合は 0 ベクトルになる

    void   init(double C=1.0) { x = y = z = (T)0; n = 0.0; c = C; d = 0;}   ///< 0 ベクトルにする．C は信頼度
    void   set(T X, T Y=0, T Z=0, double N=0.0, double C=1.0, int D=0);

    // 別名
    T&     element1(void) { return x;}   ///< x の参照
    T&     element2(void) { return y;}   ///< y の参照
    T&     element3(void) { return z;}   ///< z の参照
    T&     element(int i) { if(i==1) return x; else if(i==2) return y; else if(i==3) return z; else return x;}   ///< i 番目（1～3）の要素の参照．範囲外は x

    template <typename R> Vector<T>& operator = (const Vector<R> a) { x=(T)a.x; y=(T)a.y; z=(T)a.z; n=a.n; c=a.c; d=a.d; return *this;}
};


template <typename T> Vector<T> Vector<T>::normalize(void)
{
    double nrm = VectorNorm3(x, y, z);

    // 0 除算をしない．非有限の入力は失敗（零ベクトル，n=0）．ノルムが double の正規化数の範囲を外れる
    // 有限の入力（double の範囲を超える，又は非正規化数になる）は，丸めたノルムで割らずに 2のべき乗で
    // スケーリングした座標で正規化する．Zero_Eps による零の判定の意味と，通常の入力の結果は従来と同じ．
    double mx = Max(Xabs((double)x), Max(Xabs((double)y), Xabs((double)z)));
    if (std::isfinite(nrm) && nrm>=(std::numeric_limits<double>::min)() && nrm>=Zero_Eps) {
        x  = (T)(x/nrm);
        y  = (T)(y/nrm);
        z  = (T)(z/nrm);
        n  = 1.0;
    }
    else if (std::isfinite(mx) && mx>0.0 && (std::isinf(nrm) || nrm>=Zero_Eps)) {
        int ex = 0;
        std::frexp(mx, &ex);
        double sx = std::ldexp((double)x, -ex), sy = std::ldexp((double)y, -ex), sz = std::ldexp((double)z, -ex);
        double sn = std::sqrt(sx*sx + sy*sy + sz*sz);
        x  = (T)(sx/sn);
        y  = (T)(sy/sn);
        z  = (T)(sz/sn);
        n  = 1.0;
    }
    else {
        init();
    }

    return *this;
}


/**
<code>template &lt;typename T&gt; void Vector&lt;T&gt;::set(T X, T Y, T Z, double N)</code>

3次元ベクトルに値をセット．@n
N が正の場合は，N をノルムのキャッシュ n としてそのまま使う（検査しない）．N が 0以下の場合はノルムを計算する．
*/
template <typename T> inline void Vector<T>::set(T X, T Y, T Z, double N, double C, int D) 
{
    x  = X;
    y  = Y;
    z  = Z;
    n  = N;
    c  = C;
    d  = D;

    if (n<=0.0) {
        n = VectorNorm3(x, y, z);
    }
}


// Cast 
/// 要素の型を変換する．
template <typename T, typename R> inline Vector<T> Cast(Vector<R> v) { return Vector<T>((T)v.x, (T)v.y, (T)v.z, v.n, v.c, v.d);}


///////////////////////////////////////////////////////////////////////////
// Vector オペレータ

template <typename T> inline Vector<T> operator - (const Vector<T> a)
{ return Vector<T>(-a.x, -a.y, -a.z, a.n, a.c, a.d); }


template <typename T> inline Vector<T> operator + (const Vector<T> a, const Vector<T> b)
{ return Vector<T>(a.x + b.x, a.y + b.y, a.z + b.z, 0.0, Min(a.c, b.c), a.d); }


template <typename T, typename R> inline Vector<T> operator + (const Vector<T> a, R c)
{ return Vector<T>(a.x + (T)c, a.y + (T)c, a.z + (T)c, 0.0, a.c, a.d); }


template <typename T, typename R> inline Vector<T> operator + (const R c, Vector<T> a)
{ return Vector<T>((T)c + a.x, (T)c + a.y, (T)c + a.z, 0.0, a.c, a.d); }


template <typename T> inline Vector<T> operator - (const Vector<T> a, const Vector<T> b)
{ return Vector<T>(a.x - b.x, a.y - b.y, a.z - b.z, 0.0, Min(a.c, b.c), a.d); }


template <typename T, typename R> inline Vector<T> operator - (const Vector<T> a, R c)
{ return Vector<T>(a.x - (T)c, a.y - (T)c, a.z - (T)c, 0.0, a.c, a.d); }


template <typename T, typename R> inline Vector<T> operator - (R c, const Vector<T> a)
{ return Vector<T>((T)c - a.x, (T)c - a.y, (T)c - a.z, 0.0, a.c, a.d); }


template <typename T, typename R> inline Vector<T> operator * (const R d, const Vector<T> a)
{ return Vector<T>((T)d*a.x, (T)d*a.y, (T)d*a.z, (T)d*a.n, a.c, a.d); }


template <typename T, typename R> inline Vector<T> operator * (const Vector<T> a, const R d)
{ return Vector<T>(a.x*(T)d, a.y*(T)d, a.z*(T)d, a.n*(T)d, a.c, a.d); }


template <typename T, typename R> inline Vector<T> operator / (const Vector<T> a, const R d)
{ return Vector<T>(a.x/(T)d, a.y/(T)d, a.z/(T)d, a.n/(T)d, a.c, a.d); }


template <typename T, typename R> inline Vector<T> operator / (const R d, const Vector<T> a)
{ return Vector<T>((T)d/a.x, (T)d/a.y, (T)d/a.z, 0.0, a.c, a.d); }
//    v.norm();
//    return v;
//}


template <typename T> inline Vector<T> operator += (Vector<T>& a, const Vector<T> b)
{ a = a + b; return a; }


template <typename T, typename R> inline Vector<T> operator += (Vector<T>& a, const Vector<R> b)
{ a = a + Cast<T>(b); return a; }


template <typename T> inline Vector<T> operator -= (Vector<T>& a, const Vector<T> b)
{ a = a - b; return a; }


template <typename T, typename R> inline Vector<T> operator -= (Vector<T>& a, const Vector<R> b)
{ a = a - Cast<T>(b); return a; }


/// Cross product  外積
template <typename T> inline Vector<T> operator ^ (const Vector<T> a, const Vector<T> b)
{ return Vector<T>(a.y*b.z-a.z*b.y, a.z*b.x-a.x*b.z, a.x*b.y-a.y*b.x, 0.0, Min(a.c, b.c)); }


/// Dot product    内積
template <typename T> inline T operator * (const Vector<T> a, const Vector<T> b)
{ return (a.x*b.x + a.y*b.y + a.z*b.z); }


template <typename T> inline bool operator == (const Vector<T> v1, const Vector<T> v2)
{ return (v1.x == v2.x && v1.y == v2.y && v1.z == v2.z); }


template <typename T> inline bool operator != (const Vector<T> v1, const Vector<T> v2)
{ return (v1.x != v2.x || v1.y != v2.y || v1.z != v2.z); }


/**
整数型の中点の座標 (a+b)/2．0 の方向に切り捨てる（整数の除算と同じ）．a+b のオーバーフローを避ける．
*/
template <typename T> inline T _VectorMidValue(T a, T b, const std::true_type&)
{
    bool ovf = (b>(T)0 && a>(std::numeric_limits<T>::max)()-b) || (b<(T)0 && a<std::numeric_limits<T>::lowest()-b);
    if (!ovf) return (T)((a + b)/(T)2);
    // オーバーフローするのは a と b が同符号の場合だけ．この場合は各々の半分の和で 0 の方向に切り捨てた値になる
    return (T)(a/(T)2 + b/(T)2 + (a%(T)2 + b%(T)2)/(T)2);
}


template <typename T> inline T _VectorMidValue(T a, T b, const std::false_type&)     // 浮動小数点型では使わない
{
    return (T)((a + b)*(T)0.5);
}


template <typename T> inline T _VectorMidValue(T a, T b)
{
    return _VectorMidValue(a, b, std::integral_constant<bool, std::numeric_limits<T>::is_integer>());
}


/**
点a と b の中点（a,b は位置ベクトル）．@n
浮動小数点型は従来どおり 0.5*(a+b)．整数型は各座標を (a+b)/2 で計算し，0 の方向に切り捨てる
（以前は 0.5 が先に T にキャストされて 0 になっていた）．
*/
template <typename T> inline Vector<T> MidPoint(const Vector<T> a, const Vector<T> b)
{
    if (std::numeric_limits<T>::is_integer) {
        return Vector<T>(_VectorMidValue(a.x, b.x), _VectorMidValue(a.y, b.y), _VectorMidValue(a.z, b.z), 0.0, Min(a.c, b.c), a.d);
    }
    return 0.5*(a+b);
}


//
/// 点a と b の距離　（a,b は位置ベクトル）
template <typename T> inline double VectorDist(const Vector<T> a, const Vector<T> b)
{
    return (b-a).norm();
}


template <typename T> inline bool operator < (const Vector<T> v1, const Vector<T> v2)
{
    if (v1.x != v2.x) return v1.x < v2.x;
    if (v1.y != v2.y) return v1.y < v2.y;
    if (v1.z != v2.z) return v1.z < v2.z;
    return false;
}



///////////////////////////////////////////////////////////////////////////

/**
v1, v2 が同じ点かチェックする．信頼度は考慮しない．@n
2点の距離が Vector_Tolerance 以下の場合に true．@n
<ul>
<li>座標に NaN，±Inf がある場合は false（一致として扱わない）．</li>
<li>Vector_Tolerance が 0 の場合は，座標が厳密に一致する場合だけ true．</li>
<li>整数型は差を符号なし 64bit で正確に求める（符号付きオーバーフローと，double への変換による隣接値の同一視を避ける）．</li>
<li>距離は二乗のオーバーフロー／アンダーフローを避けて計算する (_SameVectorDiff())．非正規化数の距離も正しく比べる．</li>
<li>T は 64bit 以下の整数型と，double 以下の浮動小数点型 (float，double)．それ以外 (long double など) はコンパイルエラー．</li>
<li>以前は距離の二乗を T で計算して Vector_Tolerance の二乗と比べていたので，距離が tol とほぼ等しい境界では，丸めの違いで結果が変わる場合がある．</li>
</ul>
*/
template <typename T> inline bool same_vector(Vector<T> v1, Vector<T> v2)
{
    if (!VectorFiniteValue(v1.x) || !VectorFiniteValue(v1.y) || !VectorFiniteValue(v1.z)) return false;
    if (!VectorFiniteValue(v2.x) || !VectorFiniteValue(v2.y) || !VectorFiniteValue(v2.z)) return false;

    double d[3];
    d[0] = VectorAbsDiff(v1.x, v2.x);
    d[1] = VectorAbsDiff(v1.y, v2.y);
    d[2] = VectorAbsDiff(v1.z, v2.z);
    return _SameVectorDiff(d, 3, Vector_Tolerance);
}


/// Vector の配列 (n個) を複製する．戻り値は new[] で確保するので delete[] で解放すること．
template <typename T> inline Vector<T>* dupVector(Vector<T>* a, int n)
{
    if (a==NULL || n<=0) return NULL;
    Vector<T>* v = new (std::nothrow) Vector<T>[n];
    if (v==NULL) return NULL;

    for (int i=0; i<n; i++) v[i] = a[i];

    return v;
}


/// angle between a and b
template <typename T> inline double VectorAngle(Vector<T> a, Vector<T> b)
{
    a.normalize();
    b.normalize();
    if (a.n<Zero_Eps || b.n<Zero_Eps) return 0.0;

    double cs = a*b;
    if      (cs>=1.0)  return 0.0;
    else if (cs<=-1.0) return PI;
    
    return acos(a*b);
}


/// ベクトル a→b と b→c のなす角（ラジアン．0～π）を返す．まっすぐ並んでいる場合は 0．
template <typename T> inline double VectorAngle(Vector<T> a, Vector<T> b,  Vector<T> c)
{
    return VectorAngle(b-a, c-b);
}


//
/// Normal Vector of 3 Vectors with Newell Mothod
template <typename T> inline Vector<T> NewellMethod(Vector<T> v1, Vector<T> v2, Vector<T> v3)
{
    Vector<T> vect;

    vect.x = (v1.y-v2.y)*(v1.z+v2.z) + (v2.y-v3.y)*(v2.z+v3.z) + (v3.y-v1.y)*(v3.z+v1.z);
    vect.y = (v1.z-v2.z)*(v1.x+v2.x) + (v2.z-v3.z)*(v2.x+v3.x) + (v3.z-v1.z)*(v3.x+v1.x);
    vect.z = (v1.x-v2.x)*(v1.y+v2.y) + (v2.x-v3.x)*(v2.y+v3.y) + (v3.x-v1.x)*(v3.y+v1.y);
    vect.n = 0.0;
    vect.c = Min(v1.c, v2.c);
    vect.c = Min(v3.c, vect.c);

    return vect;
}


/// 3点の法線ベクトルを計算する．NewellMethod() と同じ．
template <typename T> inline Vector<T> NewellMethod3(Vector<T> v1, Vector<T> v2, Vector<T> v3)
{
    return NewellMethod(v1, v2, v3);
}


/// 4点の法線ベクトルを Newell の方法で計算する．正規化はしない．
template <typename T> inline Vector<T> NewellMethod4(Vector<T> v1, Vector<T> v2, Vector<T> v3, Vector<T> v4)
{
    Vector<T> vect;

    vect.x = (v1.y-v2.y)*(v1.z+v2.z) + (v2.y-v3.y)*(v2.z+v3.z) + (v3.y-v4.y)*(v3.z+v4.z) + (v4.y-v1.y)*(v4.z+v1.z);
    vect.y = (v1.z-v2.z)*(v1.x+v2.x) + (v2.z-v3.z)*(v2.x+v3.x) + (v3.z-v4.z)*(v3.x+v4.x) + (v4.z-v1.z)*(v4.x+v1.x);
    vect.z = (v1.x-v2.x)*(v1.y+v2.y) + (v2.x-v3.x)*(v2.y+v3.y) + (v3.x-v4.x)*(v3.y+v4.y) + (v4.x-v1.x)*(v4.y+v1.y);
    vect.n = 0.0;
    vect.c = Min(v1.c, v2.c);
    vect.c = Min(v3.c, vect.c);
    vect.c = Min(v4.c, vect.c);
    return vect;
}


/**
4階（3次）Bスプライン曲線補間．
2次の導関数が両端で 0の条件有り．

P(t) = 1/6*(1-t)^3*Q0 + (1/2*t^3 - t^2 + 2/3)*Q1 + (-1/2*t^3 + 1/2*t^2 + 1/2*t + 1/6)*Q2 + 1/6*t^3*Q3
    Q0 = 2*P(0) - P(1);
    Q1 = P(0)
    Q2 = P(1)
    Q3 = 2*P(1) - P(0)
*/
template <typename T> inline Vector<T> BSplineInterp4(Vector<T> p0, Vector<T> p1, double t)
{
    // 整数型: double で補間して，最も近い整数に丸める（以前は係数が先に T にキャストされて 0 になっていた）．
    if (std::numeric_limits<T>::is_integer) {
        Vector<double> d0((double)p0.x, (double)p0.y, (double)p0.z, 0.0, p0.c, p0.d);
        Vector<double> d1((double)p1.x, (double)p1.y, (double)p1.z, 0.0, p1.c, p1.d);
        Vector<double> dv = BSplineInterp4(d0, d1, t);
        return Vector<T>(_VectorRoundToT<T>(dv.x), _VectorRoundToT<T>(dv.y), _VectorRoundToT<T>(dv.z), 0.0, dv.c, dv.d);
    }

    Vector<T> q0 = 2*p0 - p1;
//  Vector<T> q1 = p0;
//  Vector<T> q2 = p1;
    Vector<T> q3 = 2*p1 - p0;

    double t2 = t*t;
    double t3 = t2*t;
    
    double c0 = (t2 - t)*0.5 + (1.0 - t3)*0.16666666666666667;   // 1/6*(1-t)^3
    double c1 = t3*0.5 - t2 + 0.66666666666666667;               // 1/2*t3 - t2 + 2/3
    double c2 = (t + t2 - t3)*0.5 + 0.16666666666666667;         // -1/2*t3 + 1/2*t2 + 1/2*t + 1/6
    double c3 = t3*0.16666666666666667;                          // 1/6*t3

    Vector<T> vect = c0*q0 + c1*p0 + c2*p1 + c3*q3;

    return vect;
}



/////////////////////////////////////////////////////////////////////////////////////////////////////////////
// 3D多角形座標
//

/**
<code>template &lt;typename T=int&gt; class DllExport  PCoordinate</code>

多角形の座標の値を格納するクラス

*/
template <typename T=int> class DllExport  PCoordinate
{
public:
    int  dim;               ///< 角数
    Vector<T>** point;      ///< データ

public:
    PCoordinate(void)  { dim = 0; point = NULL;}
    PCoordinate(int n) { init(n);}

    virtual ~PCoordinate(void) {}       ///< デストラクタは解放しない（浅いコピーで共有するため）．free() は手動で呼び出す．
    //
    /// n個の点の領域を確保する．現在の point は解放しない（浅いコピーと共有している場合があるため）．
    /// 確保できない場合（n が 0以下，大きさが不正，メモリ不足）は空 (dim=0, point=NULL) になる．
    /// 自分が単独で所有している point を解放してから確保し直す場合は reset() を使う．
    void  init(int n) {
        dim   = 0;
        point = NULL;

        if (n>0 && (size_t)n<=SIZE_MAX/sizeof(Vector<T>*)) {
            Vector<T>** pp = (Vector<T>**)malloc(sizeof(Vector<T>*)*(size_t)n);
            if (pp!=NULL) {
                for (int i=0; i<n; i++) {
                    pp[i] = new (std::nothrow) Vector<T>();
                    if (pp[i]==NULL) {          // 途中で失敗した場合は，確保した分を解放して空にする
                        for (int j=0; j<i; j++) delete(pp[j]);
                        ::free(pp);
                        return;
                    }
                }
                point = pp;
                dim   = n;
            }
        }
    }

    /// 自分が所有している point を解放してから，n個の点の領域を確保し直す．point を他と共有している場合は使わないこと．
    void  reset(int n) { free(); init(n);}

    /// m 番目（0 から）の点の座標を設定する．範囲外の m は無視する．
    void  set(int m, T x, T y=0, T z=0, double n=0.0) {
        if (m>=0 && m<dim && point!=NULL) point[m]->set(x, y, z, n); 
    }       
    
    void  clear(void) {
        if (point!=NULL) {
            for (int i=0; i<dim; i++) point[i]->set((T)0);
        }
    }

    void  free(void) {
        if (point!=NULL) {
            for (int i=0; i<dim; i++) delete(point[i]);
            ::free(point);
            point = NULL;
        }
        dim = 0;
    }

};



/////////////////////////////////////////////////////////////////////////////////////////////////////////////
// 境界構造体
//

/**
<code>template &lt;typename T=int&gt; class RBound</code>

3Dデータの境界情報を保存する型． @n
空間 (x, y, z) の演算（enlarge, multiple, fusion, commonarea, cutdown, outofBounds）は汎用の tmin, tmax を更新・参照しない．
*/
template <typename T=int> class DllExport RBound 
{
public:
    T   xmin;       ///< x軸境界の最小値．
    T   xmax;       ///< x軸境界の最大値．
    T   ymin;       ///< y軸境界の最小値．
    T   ymax;       ///< y軸境界の最大値．
    T   zmin;       ///< z軸境界の最小値．
    T   zmax;       ///< z軸境界の最大値．
    T   tmin;       ///< 汎用．
    T   tmax;       ///< 汎用．

public:

    RBound(T XMin=(T)0, T XMax=(T)0, T YMin=(T)0, T YMax=(T)0, T ZMin=(T)0, T ZMax=(T)0, T TMin=(T)0, T TMax=(T)0) {
        set(XMin, XMax, YMin, YMax, ZMin, ZMax, TMin, TMax);
    }

    virtual ~RBound() {}

    //
    void  set(T XMin=(T)0, T XMax=(T)0, T YMin=(T)0, T YMax=(T)0, T ZMin=(T)0, T ZMax=(T)0, T TMin=(T)0, T TMax=(T)0){
        xmin = XMin;
        ymin = YMin;
        zmin = ZMin;
        xmax = XMax;
        ymax = YMax;
        zmax = ZMax;
        tmin = TMin;
        tmax = TMax;
    }       

    void init() { xmin = xmax = ymin = ymax = zmin = zmax = tmin = tmax = (T)0;}   ///< 全ての値を 0 にする

    ///////////////////////////////////////////
    // 拡大

    /// 境界構造体 bound を広げる
    void  enlarge(T f) {
        xmin -= f;
        ymin -= f;
        zmin -= f;
        xmax += f;
        ymax += f;
        zmax += f;
    }

    /// 境界の座標を f倍する．f が負の場合は min と max を入れ替えて，min<=max の順序を保つ．tmin, tmax は変更しない．
    void  multiple(T f) {
        xmin *= f;
        ymin *= f;
        zmin *= f;
        xmax *= f;
        ymax *= f;
        zmax *= f;
        if (f<(T)0) {
            T w;
            w = xmin; xmin = xmax; xmax = w;
            w = ymin; ymin = ymax; ymax = w;
            w = zmin; zmin = zmax; zmax = w;
        }
    }

    ///////////////////////////////////////////
    // 融合

    /// 境界構造体 bound と融合させる
    void  fusion(RBound<T> bound) {
        xmin = Min(xmin, bound.xmin);
        ymin = Min(ymin, bound.ymin);
        zmin = Min(zmin, bound.zmin);
        xmax = Max(xmax, bound.xmax);
        ymax = Max(ymax, bound.ymax);
        zmax = Max(zmax, bound.zmax);
    }

    /// ベクトル vect と融合させる  
    void  fusion(Vector<T> vect){
        xmin = Min(xmin, vect.x);
        ymin = Min(ymin, vect.y);
        zmin = Min(zmin, vect.z);
        xmax = Max(xmax, vect.x);
        ymax = Max(ymax, vect.y);
        zmax = Max(zmax, vect.z);
    }

    /// ポイントと融合させる  
    void  fusion(T x, T y, T z){
        xmin = Min(xmin, x);
        ymin = Min(ymin, y);
        zmin = Min(zmin, z);
        xmax = Max(xmax, x);
        ymax = Max(ymax, y);
        zmax = Max(zmax, z);
    }

    ///////////////////////////////////////////
    // 共通領域

    /// 境界構造体 bound との共通領域  共通領域がない場合は，min>max になる
    void  commonarea(RBound<T> bound) {
        xmin = Max(xmin, bound.xmin);
        ymin = Max(ymin, bound.ymin);
        zmin = Max(zmin, bound.zmin);
        xmax = Min(xmax, bound.xmax);
        ymax = Min(ymax, bound.ymax);
        zmax = Min(zmax, bound.zmax);
    }

    ///////////////////////////////////////////
    /// 切り出した場合の境界
    void  cutdown(RBound<T> bound) {
        xmin += bound.xmin;
        ymin += bound.ymin;
        zmin += bound.zmin;
        xmax += bound.xmin;
        ymax += bound.ymin;
        zmax += bound.zmin;
    }

    //   
    /// 境界を vect だけ平行移動する．
    void  cutdown(Vector<T> vect){
        xmin += vect.x;
        ymin += vect.y;
        zmin += vect.z;
        xmax += vect.x;
        ymax += vect.y;
        zmax += vect.z;
    }

    //  
    /// 境界を (x, y, z) だけ平行移動する．
    void  cutdown(T x, T y, T z){
        xmin += x;
        ymin += y;
        zmin += z;
        xmax += x;
        ymax += y;
        zmax += z;
    }

    /// ベクトルが位置ベクトルの場合，その点は境界外か？ 境界外：true，境界内：false．NaN を含む場合は境界外 (true)．
    bool  outofBounds(Vector<T> vect) {
        return  outofBounds(vect.x, vect.y, vect.z);
    }

    /// その点は境界外か？ 境界外：true，境界内：false．NaN を含む場合は境界外 (true)．境界上は境界内．
    bool  outofBounds(T x, T y, T z) {
        return  !(x >= xmin && x <= xmax &&
                  y >= ymin && y <= ymax &&
                  z >= zmin && z <= zmax);       // NaN の比較は false になるので，「境界内でない」で判定する
    }
};


/**
<code>template &lt;typename T&gt; inline bool disJunctBounds(RBound&lt;T&gt; b1, RBound&lt;T&gt; b2)</code>
    
境界領域b1とb2が重なっているかどうかをチェック．@n
接触しているだけ（境界の面が一致する）の場合や，厚さ 0 の境界領域が他の境界の面上にある場合も「重なっていない」とする．@n
BREPLib の IsCollisionContours() で使う FACET の境界は ComputePlaneEquation() で許容誤差 (Facet_Tolerance 以上) だけ
広げてあるので，同じ平面上の FACET の境界は厚さを持ち，重なりとして判定される．
   
@retval true   重なっていない
@retval false  重なっている 
*/
template <typename T> inline bool disJunctBounds(RBound<T> b1, RBound<T> b2)
{
    return  (b1.xmin >= b2.xmax) || (b2.xmin >= b1.xmax) || 
            (b1.ymin >= b2.ymax) || (b2.ymin >= b1.ymax) || 
            (b1.zmin >= b2.zmax) || (b2.zmin >= b1.zmax);
}



/////////////////////////////////////////////////////////////////////////////////////////////////////////////
// UVMap
//

/**
<code>template &lt;typename T=double&gt; class UVMap</code>

２次元ベクトルの定義@n
パラメトリック曲面用
*/
template <typename T=double> class DllExport UVMap
{
public:
    T   u;
    T   v;
    int d;      ///< 汎用

public:
    UVMap(T U=0, T V=0, int d=0) { set(U, V, d);}
    virtual ~UVMap(void) {}

    void   init(void) { u = v = (T)0; d = 0;}   ///< 0 にする
    void   set(T U, T V=0, int D=0) { u = U, v = V; d = D;}   ///< 値を設定する．D は汎用の値

    /// U と V の両方を反転する（1 から引く）．
    UVMap flip(void)  { u = (T)(1.0 - u); v = (T)(1.0 - v); return *this;}
    UVMap flipV(void) { v = (T)(1.0 - v); return *this;}   ///< V を反転する（1 から引く）
    UVMap flipU(void) { u = (T)(1.0 - u); return *this;}   ///< U を反転する（1 から引く）

    template <typename R> UVMap<T>& operator = (const UVMap<R> a) { u = (T)a.u; v = (T)a.v; d = a.d; return *this;}
};


// Cast 
/// 要素の型を変換する．
template <typename T, typename R> inline UVMap<T> Cast(UVMap<R> v) { return UVMap<T>((T)v.u, (T)v.v, v.d); }


///////////////////////////////////////////////////////////////////////////
// UVMap オペレータ

template <typename T> inline UVMap<T> operator - (const UVMap<T> a)
{ return UVMap<T>(-a.u, -a.v, a.d); }


template <typename T> inline UVMap<T> operator + (const UVMap<T> a, const UVMap<T> b)
{ return UVMap<T>(a.u + b.u, a.v + b.v, a.d); }


template <typename T, typename R> inline UVMap<T> operator + (const UVMap<T> a, R c)
{ return UVMap<T>(a.u + (T)c, a.v + (T)c, a.d); }


template <typename T, typename R> inline UVMap<T> operator + (const R c, UVMap<T> a)
{ return UVMap<T>((T)c + a.u, (T)c + a.v, a.d); }


template <typename T> inline UVMap<T> operator - (const UVMap<T> a, const UVMap<T> b)
{ return UVMap<T>(a.u - b.u, a.v - b.v, a.d); }


template <typename T, typename R> inline UVMap<T> operator - (const UVMap<T> a, R c)
{ return UVMap<T>(a.u - (T)c, a.v - (T)c, a.d); }


template <typename T, typename R> inline UVMap<T> operator - (const R c, UVMap<T>a)
{ return UVMap<T>((T)c - a.u, (T)c - a.v, a.d); }


template <typename T, typename R> inline UVMap<T> operator * (const R d, const UVMap<T> a)
{ return UVMap<T>((T)d*a.u, (T)d*a.v, a.d); }


template <typename T, typename R> inline UVMap<T> operator * (const UVMap<T> a, const R d)
{ return UVMap<T>(a.u*(T)d, a.v*(T)d, a.d); }


template <typename T, typename R> inline UVMap<T> operator / (const UVMap<T> a, const R d)
{ return UVMap<T>(a.u/(T)d, a.v/(T)d, a.d); }


template <typename T, typename R> inline UVMap<T> operator / (const R d, const UVMap<T> a)
{ return UVMap<T>((T)d/a.u, (T)d/a.v, a.d); }


template <typename T> inline bool operator == (const UVMap<T> a, const UVMap<T> b)
{ return (a.u == b.u && a.v == b.v); }


template <typename T> inline bool operator != (const UVMap<T> a, const UVMap<T> b)
{ return (a.u != b.u || a.v != b.v); }


template <typename T> inline UVMap<T> operator += (UVMap<T>& a, const UVMap<T> b)
{ a = a + b; return a; }


template <typename T, typename R> inline UVMap<T> operator += (UVMap<T>& a, const UVMap<R> b)
{ a = a + Cast<T>(b); return a; }


template <typename T> inline UVMap<T> operator -= (UVMap<T>& a, const UVMap<T> b)
{ a = a - b; return a; }

template <typename T, typename R> inline UVMap<T> operator -= (UVMap<T>& a, const UVMap<R> b)
{ a = a - Cast<T>(b); return a; }



/////////////////////////////////////////////////////////////////////////////////////////////////////////////
// Vector4
//

/**
<code>template &lt;typename T=double&gt; class Vector4</code>

４次元ベクトルの定義

*/
template <typename T=double> class DllExport Vector4
{
public:
    T x;
    T y;
    T z;
    T t;

    double n;       ///< ノルム
    double c;       ///< 信頼度
    int    d;       ///< 汎用

public:
    Vector4(T X=0, T Y=0, T Z=0, T U=0, double N=0.0, double C=1.0, int D=0) { set(X, Y, Z, U, N, C, D);}
    virtual ~Vector4(void) {}

    T     norm2(void) const { return (x*x + y*y + z*z + t*t);}   ///< 二乗ノルム．T で計算する（整数型ではオーバーフローに注意）．
    /// ノルムを計算して n に設定する．n はキャッシュなので，x, y, z, t を直接書き換えた場合は norm() で更新すること．
    double norm(void) { n = VectorNorm4(x, y, z, t); return n;}
    Vector4<T> normalize(void);

    void   init(double C=1.0) { x = y = z = t = (T)0; n = 0.0; c = C; d = 0;}   ///< 0 ベクトルにする．C は信頼度
    void   set(T X, T Y=0, T Z=0, T U=0, double N=0.0, double C=1.0, int D=0);

    // 別名
    T&     element1(void) { return x;}   ///< x の参照
    T&     element2(void) { return y;}   ///< y の参照
    T&     element3(void) { return z;}   ///< z の参照
    T&     element4(void) { return t;}   ///< t の参照
    T&     element(int i) { if(i==1) return x; else if(i==2) return y; else if(i==3) return z; else if(i==4) return t; else return x;}   ///< i 番目（1～4）の要素の参照．範囲外は x

    template <typename R> Vector4<T>& operator = (const Vector4<R> a) { x=(T)a.x; y=(T)a.y; z=(T)a.z; t=(T)a.t; n=a.n; c=a.c; d=a.d; return *this;}
};


/**
正規化する．Vector<T>::normalize() と同じ方法（0 除算をしない．非有限の入力は失敗．double の正規化数の範囲を外れる
ノルムは 2のべき乗でスケーリングして正規化する）．失敗した場合は零ベクトル (n=0) になる．通常の入力の結果は従来と同じ．
*/
template <typename T> Vector4<T> Vector4<T>::normalize(void)
{
    double nrm = VectorNorm4(x, y, z, t);

    double mx = Max(Max(Xabs((double)x), Xabs((double)y)), Max(Xabs((double)z), Xabs((double)t)));
    if (std::isfinite(nrm) && nrm>=(std::numeric_limits<double>::min)() && nrm>=Zero_Eps) {
        x  = (T)(x/nrm);
        y  = (T)(y/nrm);
        z  = (T)(z/nrm);
        t  = (T)(t/nrm);
        n  = 1.0;
    }
    else if (std::isfinite(mx) && mx>0.0 && (std::isinf(nrm) || nrm>=Zero_Eps)) {
        int ex = 0;
        std::frexp(mx, &ex);
        double sx = std::ldexp((double)x, -ex), sy = std::ldexp((double)y, -ex);
        double sz = std::ldexp((double)z, -ex), st = std::ldexp((double)t, -ex);
        double sn = std::sqrt(sx*sx + sy*sy + sz*sz + st*st);
        x  = (T)(sx/sn);
        y  = (T)(sy/sn);
        z  = (T)(sz/sn);
        t  = (T)(st/sn);
        n  = 1.0;
    }
    else {
        init();
    }

    return *this;
}


/**
<code>template &lt;typename T&gt; inline void Vector4&lt;T&gt;::set(T X, T Y, T Z, T U, double N, double C, int D)</code>

4次元ベクトルに値をセット．@n
N が正の場合は，N をノルムのキャッシュ n としてそのまま使う（検査しない）．N が 0以下の場合はノルムを計算する．
*/
template <typename T> inline void Vector4<T>::set(T X, T Y, T Z, T U, double N, double C, int D) 
{
    x  = X;
    y  = Y;
    z  = Z;
    t  = U;
    n  = N;
    c  = C;
    d  = D;

    if (n<=0.0) {
        n = VectorNorm4(x, y, z, t);
    }
}


// Cast 
/// 要素の型を変換する．
template <typename T, typename R> inline Vector4<T> Cast(Vector4<R> v) { return Vector4<T>((T)v.x, (T)v.y, (T)v.z, (T)v.t, v.n, v.c, v.d);}


///////////////////////////////////////////////////////////////////////////
// Vector4 オペレータ

template <typename T> inline Vector4<T> operator - (const Vector4<T> a)
{ return Vector4<T>(-a.x, -a.y, -a.z, -a.t, a.n, a.c, a.d); }


template <typename T> inline Vector4<T> operator + (const Vector4<T> a, const Vector4<T> b)
{ return Vector4<T>(a.x + b.x, a.y + b.y, a.z + b.z, a.t + b.t, 0.0, Min(a.c, b.c), a.d); }


template <typename T, typename R> inline Vector4<T> operator + (const Vector4<T> a, R c)
{ return Vector4<T>(a.x + (T)c, a.y + (T)c, a.z + (T)c, a.t + (T)c, 0.0, a.c, a.d); }


template <typename T, typename R> inline Vector4<T> operator + (const R c, Vector4<T> a)
{ return Vector4<T>((T)c + a.x, (T)c + a.y, (T)c + a.z, (T)c + a.t, 0.0, a.c, a.d); }


template <typename T> inline Vector4<T> operator - (const Vector4<T> a, const Vector4<T> b)
{ return Vector4<T>(a.x - b.x, a.y - b.y, a.z - b.z, a.t - b.t, 0.0, Min(a.c, b.c), a.d); }


template <typename T, typename R> inline Vector4<T> operator - (const Vector4<T> a, R c)
{ return Vector4<T>(a.x - (T)c, a.y - (T)c, a.z - (T)c, a.t - (T)c, 0.0, a.c, a.d); }


template <typename T, typename R> inline Vector4<T> operator - (R c, const Vector4<T> a)
{ return Vector4<T>((T)c - a.x, (T)c - a.y, (T)c - a.z, (T)c - a.t, 0.0, a.c, a.d); }


template <typename T, typename R> inline Vector4<T> operator * (const R d, const Vector4<T> a)
{ return Vector4<T>((T)d*a.x, (T)d*a.y, (T)d*a.z, (T)d*a.t, (T)d*a.n, a.c, a.d); }


template <typename T, typename R> inline Vector4<T> operator * (const Vector4<T> a, const R d)
{ return Vector4<T>(a.x*(T)d, a.y*(T)d, a.z*(T)d, a.t*(T)d, a.n*(T)d, a.c, a.d); }


template <typename T, typename R> inline Vector4<T> operator / (const Vector4<T> a, const R d)
{ return Vector4<T>(a.x/(T)d, a.y/(T)d, a.z/(T)d, a.t/(T)d, a.n/(T)d, a.c, a.d); }


template <typename T, typename R> inline Vector4<T> operator / (const R d, const Vector4<T> a)
{ return Vector4<T>((T)d/a.x, (T)d/a.y, (T)d/a.z, (T)d/a.t, 0.0, a.c, a.d) ;}


template <typename T> inline Vector4<T> operator += (Vector4<T>& a, const Vector4<T> b)
{ a = a + b; return a; }


template <typename T, typename R> inline Vector4<T> operator += (Vector4<T>& a, const Vector4<R> b)
{ a = a + Cast<T>(b); return a; }


template <typename T> inline Vector4<T> operator -= (Vector4<T>& a, const Vector4<T> b)
{ a = a - b; return a; }

template <typename T, typename R> inline Vector4<T> operator -= (Vector4<T>& a, const Vector4<R> b)
{ a = a - Cast<T>(b); return a; }


/// Dot product    内積
template <typename T> inline T operator * (const Vector4<T> a, const Vector4<T> b)
{ return (a.x*b.x + a.y*b.y + a.z*b.z + a.t*b.t); }


template <typename T> inline bool operator == (const Vector4<T> v1, const Vector4<T> v2)
{ return (v1.x == v2.x && v1.y == v2.y && v1.z == v2.z && v1.t == v2.t); }


template <typename T> inline bool operator != (const Vector4<T> v1, const Vector4<T> v2)
{ return (v1.x != v2.x || v1.y != v2.y || v1.z != v2.z || v1.t != v2.t); }


/// 点a と b の中点．整数型は各座標を (a+b)/2 で計算し，0 の方向に切り捨てる（MidPoint(Vector<T>, Vector<T>) と同じ）．
template <typename T> inline Vector4<T> MidPoint(const Vector4<T> a, const Vector4<T> b)
{
    if (std::numeric_limits<T>::is_integer) {
        return Vector4<T>(_VectorMidValue(a.x, b.x), _VectorMidValue(a.y, b.y), _VectorMidValue(a.z, b.z), _VectorMidValue(a.t, b.t), 0.0, Min(a.c, b.c), a.d);
    }
    return 0.5*(a+b);
}


//
/// 点a と b の距離　（a,b は位置ベクトル）
template <typename T> inline double Vector4Dist(const Vector4<T> a, const Vector4<T> b)
{
    //return (b-a).n;
    return (b-a).norm();
}


template <typename T> inline bool operator < (const Vector4<T> v1, const Vector4<T> v2)
{
    if (v1.x != v2.x) return v1.x < v2.x;
    if (v1.y != v2.y) return v1.y < v2.y;
    if (v1.z != v2.z) return v1.z < v2.z;
    if (v1.t != v2.t) return v1.t < v2.t;
    return false;
}


///////////////////////////////////////////////////////////////////////////

/**
v1, v2 が同じ点かチェックする．信頼度は考慮しない．判定の方法は same_vector(Vector<T>, Vector<T>) と同じ（4要素）．
*/
template <typename T> inline bool same_vector(Vector4<T> v1, Vector4<T> v2)
{
    if (!VectorFiniteValue(v1.x) || !VectorFiniteValue(v1.y) || !VectorFiniteValue(v1.z) || !VectorFiniteValue(v1.t)) return false;
    if (!VectorFiniteValue(v2.x) || !VectorFiniteValue(v2.y) || !VectorFiniteValue(v2.z) || !VectorFiniteValue(v2.t)) return false;

    double d[4];
    d[0] = VectorAbsDiff(v1.x, v2.x);
    d[1] = VectorAbsDiff(v1.y, v2.y);
    d[2] = VectorAbsDiff(v1.z, v2.z);
    d[3] = VectorAbsDiff(v1.t, v2.t);
    return _SameVectorDiff(d, 4, Vector_Tolerance);
}


/// Vector4 の配列 (n個) を複製する．戻り値は new[] で確保するので delete[] で解放すること．
template <typename T> inline Vector4<T>* dupVector4(Vector4<T>* a, int n)
{
    if (a==NULL || n<=0) return NULL;
    Vector4<T>* v = new (std::nothrow) Vector4<T>[n];
    if (v==NULL) return NULL;

    for (int i=0; i<n; i++) v[i] = a[i];

    return v;
}


/// angle between a and b
template <typename T> inline double Vector4Angle(Vector4<T> a, Vector4<T> b)
{
    a.normalize();
    b.normalize();
    if (a.n<Zero_Eps || b.n<Zero_Eps) return 0.0;

    double cs = a*b;
    if      (cs>=1.0)  return 0.0;
    else if (cs<=-1.0) return PI;
    
    return acos(a*b);
}


/// ベクトル b-a と c-b のなす角（ラジアン）を返す．
template <typename T> inline double Vector4Angle(Vector4<T> a, Vector4<T> b,  Vector4<T> c)
{
    return Vector4Angle(b-a, c-b);
}



}       // namespace

#endif 

