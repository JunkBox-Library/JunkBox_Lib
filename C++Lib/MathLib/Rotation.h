#ifndef  __JBXL_CPP_QUATERNION_H_
#define  __JBXL_CPP_QUATERNION_H_

/**
@brief    回転を表すクォータニオンのテンプレートクラス Quaternion と，オイラー角，回転行列，クォータニオンの相互変換
@file     Rotation.h
@author   Fumi.Iseki (C)

オイラー角は，X, Y, Z 軸の 6通りの順序に対応する．
*/

#include  "Matrix++.h"
#include  "Vector.h"

#include  <cmath>
#include  <limits>


//
namespace  jbxl {


/////////////////////////////////////////////////////////////////////////////////////////////////////////////
// クォータニオン
//

template <typename T> class  DllExport Quaternion;

// Q -> E: vct を渡す場合は，2要素以上の書き込み可能な配列を指定する．
// 成功時は vct[0] に戻り値と同じ第1解，vct[1] に第2解を格納する．
template <typename T> Vector<T>  Quaternion2ExtEulerXYZ(Quaternion<T> qut, Vector<T>* vct=NULL);
template <typename T> Vector<T>  Quaternion2ExtEulerZYX(Quaternion<T> qut, Vector<T>* vct=NULL);
template <typename T> Vector<T>  Quaternion2ExtEulerXZY(Quaternion<T> qut, Vector<T>* vct=NULL);
template <typename T> Vector<T>  Quaternion2ExtEulerYZX(Quaternion<T> qut, Vector<T>* vct=NULL);
template <typename T> Vector<T>  Quaternion2ExtEulerYXZ(Quaternion<T> qut, Vector<T>* vct=NULL);
template <typename T> Vector<T>  Quaternion2ExtEulerZXY(Quaternion<T> qut, Vector<T>* vct=NULL);



////////////////////////////////////////////////////////////////////////////////////////////////

/**
class  DllExport Quaternion

クォータニオンの定義

回転の合成：A*B => Bの回転 -> Aの回転

@par ノルムと回転
<ul>
<li>n はノルムのキャッシュである．s, x, y, z を直接書き換えた場合は norm() で更新すること．</li>
<li>一般の四元数の演算（積，和，スカラー倍）は正規化しない（四元数の代数としての性質を保つ）．積の n は計算し直す．</li>
<li>回転として使う関数（getRotMatrix()，execRotation()，execInvRotation()，VectorRotation()，VectorInvRotation()，
  getAngle()，getMathAngle()，SlerpQuaternion()）は，n を信用せずに実際のノルムを調べ，1 でない場合は正規化した
  クォータニオンで計算する．ゼロ，又は有限でない成分を持つクォータニオンは，normalize() と同じく単位回転として扱う．
  getRotMatrix() は従来どおり自分自身を正規化する．他の関数は自分自身（引数）を変更しない．</li>
<li>信頼度 c が負のクォータニオンは無効な回転を表す．回転として使う関数は，無効な回転を単位回転（ベクトルを変えない）として扱う．
  <ul>
  <li>getRotMatrix() は単位行列を返す（自分自身は変更しない）．</li>
  <li>execRotation()，execInvRotation()，VectorRotation()，VectorInvRotation() は座標を変えず，結果の c を v.c と q.c の小さい方
    （負）にして無効を伝える．配列版は座標を変えない．</li>
  <li>getAngle()，getMathAngle() は 0．SlerpQuaternion() は無効 (c=-1) の単位クォータニオンを返す．</li>
  <li>AffineTrans の成分による変換と，成分から作る行列も単位回転とする．</li>
  </ul>
  一般の四元数の演算（積など）は従来どおりで，どちらかが無効なら無効 (init(-1)) を返す．</li>
</ul>
*/
template <typename T=double> class  DllExport Quaternion
{
public:
    T    s;     ///< cos(θ/2)
    T    x;     ///< x 成分
    T    y;     ///< y 成分
    T    z;     ///< z 成分

    T    n;     ///< ノルム
    T    c;     ///< 信頼度

public:
    Quaternion(void)  { init();}
    Quaternion(T S, T X, T Y, T Z, T N=(T)0.0, T C=(T)1.0) { set(S, X, Y, Z, N, C);}
    Quaternion(T S, Vector<T> v) { setRotation(S, v);}
    virtual ~Quaternion(void) {}

    /// 実際のノルムを計算して n に設定し，その値を返す．正規化はしない．
    T       norm(void)  { n = (T)VectorNorm4(s, x, y, z); return n;}
    void    normalize(void);
    /// 実際のノルムの二乗が 1 と丸め誤差 (16 ulp) の範囲で等しいか．n のキャッシュは使わない．NaN は false．
    bool    _is_unit_norm(void) const { T d = s*s + x*x + y*y + z*z - (T)1.0; T e = (T)16.0*std::numeric_limits<T>::epsilon(); return d<=e && d>=-e;}
    /// 回転に使うクォータニオン．ノルムが 1 なら自分自身，そうでなければ正規化した複製 (ゼロ／非有限は単位回転)．
    /// 無効な回転 (c<0) は単位回転．信頼度 c は変えない．
    Quaternion<T> _rotation_quaternion(void) const { Quaternion<T> q = *this; T cc = q.c; if (cc<(T)0.0) q.init(cc); else if (!q._is_unit_norm()) { q.normalize(); q.c = cc;} return q;}

    void    set(T S, T X, T Y, T Z, T N=(T)0.0, T C=(T)1.0);   ///< 成分を設定する．S がスカラー部，(X, Y, Z) がベクトル部．C は信頼度．正規化はしない
    /// 回転しないクォータニオン（単位元）にする．C は信頼度．
    void    init(T C=(T)1.0)  { s=n=(T)1.0; x=y=z=(T)0.0; c=C;}

    /// ベクトル部 (x, y, z) を返す．
    Vector<T> getVector() { Vector<T> v(x, y, z, (T)0.0, c); return v;}
    /// スカラー部 s を返す．
    T         getScalar() { return s;}
    T         getAngle()  { return (T)(2.0*acos(_cos_half_angle()));}    ///< 0〜2π．ノルムが 1 でない場合は正規化した値で計算する
    T         getMathAngle() { T t=(T)(2.0*acos(_cos_half_angle())); if(t>(T)PI)t-=(T)PI2; return t;} ///< -π〜π
    /// cos(θ/2)．正規化したクォータニオンの s を，丸め誤差を考慮して [-1, 1] の範囲に制限する
    T         _cos_half_angle(void) const { Quaternion<T> q = _rotation_quaternion(); T cs = q.s; if (cs>(T)1.0) cs = (T)1.0; else if (cs<-(T)1.0) cs = -(T)1.0; return cs;}
    
    Matrix<T> getRotMatrix();

    void    setRotation(T e, Vector<T> v);
    void    setRotation(T e, T X, T Y, T Z, T N=(T)0.0) { Vector<T> v(X, Y, Z, N); setRotation(e, v);}   ///< 軸 (X, Y, Z) の周りに角度 e（ラジアン）回転するクォータニオンにする

    void    setRotate(T e, Vector<T> v) { setRotation(e, v);}   ///< setRotation() と同じ
    void    setRotate(T e, T X, T Y, T Z, T N=(T)0.0)   { Vector<T> v(X, Y, Z, N); setRotation(e, v);}   ///< setRotation() と同じ

    // 注：eの成分は演算順
    void    setExtEulerXYZ(Vector<T> e);    //
    void    setExtEulerZYX(Vector<T> e);    //
    void    setExtEulerXZY(Vector<T> e);    // 
    void    setExtEulerYZX(Vector<T> e);    // 
    void    setExtEulerYXZ(Vector<T> e);    // 
    void    setExtEulerZXY(Vector<T> e);    // 

    Vector<T> getExtEulerXYZ(Vector<T>* vt=NULL) { return Quaternion2ExtEulerXYZ<T>(*this, vt);}   ///< オイラー角を返す．Quaternion2ExtEulerXYZ() を参照
    Vector<T> getExtEulerZYX(Vector<T>* vt=NULL) { return Quaternion2ExtEulerZYX<T>(*this, vt);}   ///< オイラー角を返す．Quaternion2ExtEulerZYX() を参照
    Vector<T> getExtEulerXZY(Vector<T>* vt=NULL) { return Quaternion2ExtEulerXZY<T>(*this, vt);}   ///< オイラー角を返す．Quaternion2ExtEulerXZY() を参照
    Vector<T> getExtEulerYZX(Vector<T>* vt=NULL) { return Quaternion2ExtEulerYZX<T>(*this, vt);}   ///< オイラー角を返す．Quaternion2ExtEulerYZX() を参照
    Vector<T> getExtEulerYXZ(Vector<T>* vt=NULL) { return Quaternion2ExtEulerYXZ<T>(*this, vt);}   ///< オイラー角を返す．Quaternion2ExtEulerYXZ() を参照
    Vector<T> getExtEulerZXY(Vector<T>* vt=NULL) { return Quaternion2ExtEulerZXY<T>(*this, vt);}   ///< オイラー角を返す．Quaternion2ExtEulerZXY() を参照

    Vector<T> execRotation(Vector<T> v);
    Vector<T> execInvRotation(Vector<T> v);
    Vector<T> execRotate(Vector<T> v)    { return execRotation(v);}   ///< execRotation() と同じ
    Vector<T> execInvRotate(Vector<T> v) { return execInvRotation(v);}   ///< execInvRotation() と同じ
};



/////////////////////////////////////////////////////////////////////////////////////
// Quaternion オペレータ

template <typename T> inline bool operator == (const Quaternion<T> q1, const Quaternion<T> q2)
{ return (q1.s==q2.s && q1.x==q2.x && q1.y==q2.y && q1.z==q2.z); }


template <typename T> inline bool operator != (const Quaternion<T> q1, const Quaternion<T> q2)
{ return (q1.s!=q2.s || q1.x!=q2.x || q1.y!=q2.y || q1.z!=q2.z); }


///< ~ 共役
template <typename T> inline Quaternion<T> operator ~ (const Quaternion<T> a)
{ return Quaternion<T>(a.s, -a.x, -a.y, -a.z, a.n, a.c); }


//
template <typename T> inline Quaternion<T> operator - (const Quaternion<T> a)
{ return Quaternion<T>(-a.s, -a.x, -a.y, -a.z, a.n, a.c); }


template <typename T> inline Quaternion<T> operator + (const Quaternion<T> a, const Quaternion<T> b)
{ return Quaternion<T>(a.s+b.s, a.x+b.x, a.y+b.y, a.z+b.z, (T)0.0, Min(a.c, b.c)); }


template <typename T> inline Quaternion<T> operator - (const Quaternion<T> a, const Quaternion<T> b)
{ return Quaternion<T>(a.s-b.s, a.x-b.x, a.y-b.y, a.z-b.z, (T)0.0, Min(a.c, b.c)); }


template <typename T, typename R> inline Quaternion<T> operator * (const R d, const Quaternion<T> a)
{ return Quaternion<T>((T)d*a.s, (T)d*a.x, (T)d*a.y, (T)d*a.z, (T)d*a.n, a.c); }


template <typename T, typename R> inline Quaternion<T> operator * (const Quaternion<T> a, const R d)
{ return Quaternion<T>(a.s*(T)d, a.x*(T)d, a.y*(T)d, a.z*(T)d, a.n*(T)d, a.c); }


template <typename T, typename R> inline Quaternion<T> operator / (const Quaternion<T> a, const R d)
{ return Quaternion<T>(a.s/(T)d, a.x/(T)d, a.y/(T)d, a.z/(T)d, a.n/(T)d, a.c); }


/**
演算順序 A*B = Bの回転 -> Aの回転
*/
template <typename T> inline Quaternion<T> operator * (const Quaternion<T> a, const Quaternion<T> b)
{
    Quaternion<T> quat;
    if (a.c<(T)0.0 || b.c<(T)0.0) quat.init(-(T)1.0);
    else  quat.set(a.s*b.s-a.x*b.x-a.y*b.y-a.z*b.z, a.s*b.x+a.x*b.s+a.y*b.z-a.z*b.y, 
                   a.s*b.y+a.y*b.s+a.z*b.x-a.x*b.z, a.s*b.z+a.z*b.s+a.x*b.y-a.y*b.x, (T)0.0, Min(a.c, b.c));     // n は計算し直す (以前は常に 1)
    return quat;
}


// *
template <typename T> inline Quaternion<T> operator * (const Quaternion<T> q, const Vector<T> v)
{ 
    Quaternion<T> quat;
    if (q.c<(T)0.0 || v.c<(T)0.0) quat.init(-(T)1.0);
    else quat.set(-q.x*v.x-q.y*v.y-q.z*v.z, q.s*v.x+q.y*v.z-q.z*v.y, 
                   q.s*v.y+q.z*v.x-q.x*v.z, q.s*v.z+q.x*v.y-q.y*v.x, (T)0.0, Min(q.c, (T)v.c));     // n は計算し直す (以前は v.n)
    return quat;
}


// *
template <typename T> inline Quaternion<T> operator * (const Vector<T> v, const Quaternion<T> q)
{ 
    Quaternion<T> quat;
    if (q.c<(T)0.0 || v.c<(T)0.0) quat.init(-(T)1.0);
    else quat.set(-v.x*q.x-v.y*q.y-v.z*q.z, v.x*q.s+v.y*q.z-v.z*q.y, 
                   v.y*q.s+v.z*q.x-v.x*q.z, v.z*q.s+v.x*q.y-v.y*q.x, (T)0.0, (T)Min(v.c, q.c));   // n は計算し直す (以前は v.n)
    return quat;
}



/////////////////////////////////////////////////////////////////////////////////////////////////////////////
// 回転行列，オイラー角，クォータニオン
//
// 注：オイラー角ベクトルの成分は演算順に指定する．
//        例 YZX回転なら e.x:Y回転，e.y:Z回転, e.z:X回転
//     オイラー角の回転は固定座標での計算（点，ベクトルの計算）
//

// E -> R
/*
template <typename T=double> Matrix<T>  ExtEulerXYZ2RotMatrix(Vector<T> eul);
template <typename T=double> Matrix<T>  ExtEulerZYX2RotMatrix(Vector<T> eul);
template <typename T=double> Matrix<T>  ExtEulerXZY2RotMatrix(Vector<T> eul);
template <typename T=double> Matrix<T>  ExtEulerYZX2RotMatrix(Vector<T> eul);
template <typename T=double> Matrix<T>  ExtEulerYXZ2RotMatrix(Vector<T> eul);
template <typename T=double> Matrix<T>  ExtEulerZXY2RotMatrix(Vector<T> eul);
*/


// R -> E
/*
template <typename T=double> Vector<T>  RotMatrix2ExtEulerXYZ(Matrix<T> mtx, Vector<T>* vct=NULL);
template <typename T=double> Vector<T>  RotMatrix2ExtEulerZYX(Matrix<T> mtx, Vector<T>* vct=NULL);
template <typename T=double> Vector<T>  RotMatrix2ExtEulerXZY(Matrix<T> mtx, Vector<T>* vct=NULL);
template <typename T=double> Vector<T>  RotMatrix2ExtEulerYZX(Matrix<T> mtx, Vector<T>* vct=NULL);
template <typename T=double> Vector<T>  RotMatrix2ExtEulerYXZ(Matrix<T> mtx, Vector<T>* vct=NULL);
template <typename T=double> Vector<T>  RotMatrix2ExtEulerZXY(Matrix<T> mtx, Vector<T>* vct=NULL);

template <typename T=double> Vector<T>  RotMatrixElements2ExtEulerXYZ(T m11, T m12, T m13, T m21, T m31, T m32, T m33, Vector<T>* vct=NULL);
template <typename T=double> Vector<T>  RotMatrixElements2ExtEulerZYX(T m11, T m12, T m13, T m21, T m23, T m31, T m33, Vector<T>* vct=NULL);
template <typename T=double> Vector<T>  RotMatrixElements2ExtEulerXZY(T m11, T m12, T m13, T m21, T m22, T m23, T m31, Vector<T>* vct=NULL);
template <typename T=double> Vector<T>  RotMatrixElements2ExtEulerYZX(T m11, T m12, T m13, T m21, T m22, T m31, T m32, Vector<T>* vct=NULL);
template <typename T=double> Vector<T>  RotMatrixElements2ExtEulerYXZ(T m12, T m21, T m22, T m23, T m31, T m32, T m33, Vector<T>* vct=NULL);
template <typename T=double> Vector<T>  RotMatrixElements2ExtEulerZXY(T m12, T m13, T m21, T m22, T m23, T m32, T m33, Vector<T>* vct=NULL);
*/


// Q -> E
/*
template <typename T=double> Vector<T>  Quaternion2ExtEulerXYZ(Quaternion<T> qut, Vector<T>* vct=NULL);
template <typename T=double> Vector<T>  Quaternion2ExtEulerZYX(Quaternion<T> qut, Vector<T>* vct=NULL);
template <typename T=double> Vector<T>  Quaternion2ExtEulerXZY(Quaternion<T> qut, Vector<T>* vct=NULL);
template <typename T=double> Vector<T>  Quaternion2ExtEulerYZX(Quaternion<T> qut, Vector<T>* vct=NULL);
template <typename T=double> Vector<T>  Quaternion2ExtEulerYXZ(Quaternion<T> qut, Vector<T>* vct=NULL);
template <typename T=double> Vector<T>  Quaternion2ExtEulerZXY(Quaternion<T> qut, Vector<T>* vct=NULL);
*/


// R -> Q
//template <typename T=double> Quaternion<T>    RotMatrix2Quaternion<T>(Matrix<T> mtx);


// Q -> R
#define          Quaternion2RotMatrix(q)  (q).getRotMatrix()


/// E -> Q   （注：eの成分は演算順）
template <typename T> inline Quaternion<T> ExtEulerXYZ2Quaternion(Vector<T> e) { Quaternion<T> q; q.setExtEulerXYZ(e); return q;}
/// 固定座標の Z, Y, X 軸の順に回転するオイラー角（ラジアン．成分は回転の順）を，クォータニオンに変換する．
template <typename T> inline Quaternion<T> ExtEulerZYX2Quaternion(Vector<T> e) { Quaternion<T> q; q.setExtEulerZYX(e); return q;}
/// 固定座標の X, Z, Y 軸の順に回転するオイラー角（ラジアン．成分は回転の順）を，クォータニオンに変換する．
template <typename T> inline Quaternion<T> ExtEulerXZY2Quaternion(Vector<T> e) { Quaternion<T> q; q.setExtEulerXZY(e); return q;}
/// 固定座標の Y, Z, X 軸の順に回転するオイラー角（ラジアン．成分は回転の順）を，クォータニオンに変換する．
template <typename T> inline Quaternion<T> ExtEulerYZX2Quaternion(Vector<T> e) { Quaternion<T> q; q.setExtEulerYZX(e); return q;}
/// 固定座標の Y, X, Z 軸の順に回転するオイラー角（ラジアン．成分は回転の順）を，クォータニオンに変換する．
template <typename T> inline Quaternion<T> ExtEulerYXZ2Quaternion(Vector<T> e) { Quaternion<T> q; q.setExtEulerYXZ(e); return q;}
/// 固定座標の Z, X, Y 軸の順に回転するオイラー角（ラジアン．成分は回転の順）を，クォータニオンに変換する．
template <typename T> inline Quaternion<T> ExtEulerZXY2Quaternion(Vector<T> e) { Quaternion<T> q; q.setExtEulerZXY(e); return q;}



/////////////////////////////////////////////////////////////////////////////////////////////////////////////
// ベクトルの回転，クォータニオン
//

//template <typename T=double>  Vector<T>    VectorRotation<T>(Vector<T> v, Quaternion<T> q);        // たぶん execRotation() よりは高速．
//template <typename T=double>  Vector<T>    VectorInvRotation<T>(Vector<T> v, Quaternion<T> q);
//template <typename T=double>  T*           VectorRotation<T>(T* v, Quaternion<T> q);
//template <typename T=double>  T*           VectorInvRotation<T>(T* v, Quaternion<T> q);
#define    VectorRotate(v, q)       VectorRotation((v),(q))
#define    VectorInvRotate(v, q)    VectorInvRotation((v), (q))

/*
template <typename T=double> Quaternion<T>    V2VQuaternion(Vector<T> a, Vector<T> b);

template <typename T=double> Quaternion<T>    PPPQuaternion(Vector<T> a, Vector<T> b, Vector<T> c);
template <typename T=double> Quaternion<T>    VPPQuaternion(Vector<T> a, Vector<T> b, Vector<T> c);
template <typename T=double> Quaternion<T>    PPVQuaternion(Vector<T> a, Vector<T> b, Vector<T> c);


template <typename T=double> Quaternion<T>    SlerpQuaternion(Quaternion<T> a, Quaternion<T> b, T t);
*/



/////////////////////////////////////////////////////////////////////////////////////////////////////////////
// クォータニオン クラス
//

template <typename T> void  Quaternion<T>::set(T S, T X, T Y, T Z, T N, T C)
{
    s  = S;
    x  = X;
    y  = Y;
    z  = Z;
    n  = N;
    c  = C;

    if (n<=0.0) {
        n = (T)VectorNorm4(s, x, y, z);
    }
}


/**
正規化する．ノルムが Zero_Eps 未満の場合，又は有限でない成分がある場合は単位クォータニオン (init()) になる．@n
0 除算をしない．ノルムが T の正規化数の範囲を外れる有限の入力 (二乗和のオーバーフロー／アンダーフロー) は，
2のべき乗でスケーリングして正規化する．通常の入力の結果は従来と同じ．@n
浮動小数点型が対象．整数型でも 0 除算はしない（Zero_Eps が 0 の場合のノルム 0 を含む）が，結果は丸められた値になる．
*/
template <typename T> void  Quaternion<T>::normalize() 
{
    T nrm = (T)sqrt(s*s + x*x + y*y + z*z);
    
    // nrm>0 は整数型のため (整数型の min() は負．Zero_Eps が 0 の場合にノルム 0 で割らない)
    if (std::isfinite((double)nrm) && nrm>(T)0 && nrm>=(std::numeric_limits<T>::min)() && nrm>=Zero_Eps) {
        s  = s/nrm;
        x  = x/nrm;
        y  = y/nrm;
        z  = z/nrm;
        n  = (T)1.0;
        return;
    }

    double mx = Max(Max(Xabs((double)s), Xabs((double)x)), Max(Xabs((double)y), Xabs((double)z)));
    if (std::isfinite(mx) && mx>0.0 && ScaledNorm4((double)s, (double)x, (double)y, (double)z)>=Zero_Eps) {
        int ex = 0;
        std::frexp(mx, &ex);
        double ss = std::ldexp((double)s, -ex), sx = std::ldexp((double)x, -ex);
        double sy = std::ldexp((double)y, -ex), sz = std::ldexp((double)z, -ex);
        double sn = std::sqrt(ss*ss + sx*sx + sy*sy + sz*sz);
        s  = (T)(ss/sn);
        x  = (T)(sx/sn);
        y  = (T)(sy/sn);
        z  = (T)(sz/sn);
        n  = (T)1.0;
    }
    else {
        init();
    }
}


/**
回転を定義する

回転軸は正規化して使う（軸の n のキャッシュは信用しない）．@n
回転軸の長さが 0（正規化できない）の場合，回転角が 0 なら単位回転 (c=1)，0 でなければ回転が定義できないので
無効な単位クォータニオン (c=-1) になる．回転角が有限でない場合も無効 (c=-1) になる．

@param e 回転角．ラジアン単位．
@param v 回転軸
*/
template <typename T> void  Quaternion<T>::setRotation(T e, Vector<T> v)
{
    if (!std::isfinite((double)e)) {
        init(-(T)1.0);
        return;
    }
    T vv = v.x*v.x + v.y*v.y + v.z*v.z - (T)1.0, ve = (T)16.0*std::numeric_limits<T>::epsilon();
    if (v.n!=(T)1.0 || !(vv<=ve && vv>=-ve)) v.normalize();
    if (v.n<=0.0) {                 // 正規化できない (長さ 0，又は有限でない)
        if (e==(T)0.0) init();
        else           init(-(T)1.0);
        return;
    }

    if (e>(T)PI)       e = e - (T)PI2;
    else if (e<-(T)PI) e = (T)PI2 + e;

    T s2 = e/(T)2.0;
    T sn =(T) sin(s2);
    s  = (T)cos(s2);
    x  = v.x*sn;
    y  = v.y*sn;
    z  = v.z*sn;
    n  = (T)v.n;
    c  = (T)1.0;
}


/**
<code>template &lt;typename T&gt; void  Quaternion&lt;T&gt;::setExtEulerYZX(Vector&lt;T&gt; e)</code>

Y->Z->X の順にオイラー角でベクトルを回転させる場合のクオータニオンを計算する．

@param e オイラー角の成分．作用させる順番に格納する．
         この場合, e.xはY軸回転，e.yはZ軸回転，e.z はX軸回転のそれぞれの回転角（ラジアン）を格納する．
*/

/// Y->Z->X
template <typename T> void  Quaternion<T>::setExtEulerYZX(Vector<T> e)
{
    Vector<T> ex((T)1.0, (T)0.0, (T)0.0, (T)1.0);  
    Vector<T> ey((T)0.0, (T)1.0, (T)0.0, (T)1.0);  
    Vector<T> ez((T)0.0, (T)0.0, (T)1.0, (T)1.0);

    Quaternion<T> qx, qy, qz;
    qy.setRotation(e.element1(), ey);
    qz.setRotation(e.element2(), ez);
    qx.setRotation(e.element3(), ex);

    (*this) = qx*qz*qy;
    if (s<(T)0.0) (*this) = - (*this);
}


/// X->Y->Z
template <typename T> void  Quaternion<T>::setExtEulerXYZ(Vector<T> e)
{
    Vector<T> ex((T)1.0, (T)0.0, (T)0.0, (T)1.0);  
    Vector<T> ey((T)0.0, (T)1.0, (T)0.0, (T)1.0);  
    Vector<T> ez((T)0.0, (T)0.0, (T)1.0, (T)1.0);

    Quaternion<T> qx, qy, qz;
    qx.setRotation(e.element1(), ex);
    qy.setRotation(e.element2(), ey);
    qz.setRotation(e.element3(), ez);

    (*this) = qz*qy*qx;
    if (s<(T)0.0) (*this) = - (*this);
}


/// Z->Y->X
template <typename T> void  Quaternion<T>::setExtEulerZYX(Vector<T> e)
{
    Vector<T> ex((T)1.0, (T)0.0, (T)0.0, (T)1.0);  
    Vector<T> ey((T)0.0, (T)1.0, (T)0.0, (T)1.0);  
    Vector<T> ez((T)0.0, (T)0.0, (T)1.0, (T)1.0);

    Quaternion<T> qx, qy, qz;
    qz.setRotation(e.element1(), ez);
    qy.setRotation(e.element2(), ey);
    qx.setRotation(e.element3(), ex);

    (*this) = qx*qy*qz;
    if (s<(T)0.0) (*this) = - (*this);
}


/// X->Z->Y
template <typename T> void  Quaternion<T>::setExtEulerXZY(Vector<T> e)
{
    Vector<T> ex((T)1.0, (T)0.0, (T)0.0, (T)1.0);  
    Vector<T> ey((T)0.0, (T)1.0, (T)0.0, (T)1.0);  
    Vector<T> ez((T)0.0, (T)0.0, (T)1.0, (T)1.0);

    Quaternion<T> qx, qy, qz;
    qx.setRotation(e.element1(), ex);
    qz.setRotation(e.element2(), ez);
    qy.setRotation(e.element3(), ey);

    (*this) = qy*qz*qx;
    if (s<(T)0.0) (*this) = - (*this);
}


/// Y->X->Z
template <typename T> void  Quaternion<T>::setExtEulerYXZ(Vector<T> e)
{
    Vector<T> ex((T)1.0, (T)0.0, (T)0.0, (T)1.0);  
    Vector<T> ey((T)0.0, (T)1.0, (T)0.0, (T)1.0);  
    Vector<T> ez((T)0.0, (T)0.0, (T)1.0, (T)1.0);

    Quaternion<T> qx, qy, qz;
    qy.setRotation(e.element1(), ey);
    qx.setRotation(e.element2(), ex);
    qz.setRotation(e.element3(), ez);

    (*this) = qz*qx*qy;
    if (s<(T)0.0) (*this) = - (*this);
}


/// Z->X->Y
template <typename T> void  Quaternion<T>::setExtEulerZXY(Vector<T> e)
{
    Vector<T> ex((T)1.0, (T)0.0, (T)0.0, (T)1.0);  
    Vector<T> ey((T)0.0, (T)1.0, (T)0.0, (T)1.0);  
    Vector<T> ez((T)0.0, (T)0.0, (T)1.0, (T)1.0);

    Quaternion<T> qx, qy, qz;
    qz.setRotation(e.element1(), ez);
    qx.setRotation(e.element2(), ex);
    qy.setRotation(e.element3(), ey);

    (*this) = qy*qx*qz;
    if (s<(T)0.0) (*this) = - (*this);
}


/**
ベクトルを回転させる場合の回転行列を求める．
同じ回転を座標軸の回転として扱うには，共役クォータニオンの getRotMatrix() を呼ぶ．

*/
/// 単位クォータニオン q の回転行列の要素 r[i][j]（i,j は 0〜2）．q の正規化は呼出し側で行う．
template <typename T> inline void  _QuaternionRotMatrix3(const Quaternion<T>& q, T r[3][3])
{
    T s = q.s, x = q.x, y = q.y, z = q.z;
    r[0][0] = (T)1.0 - (T)2.0*y*y - (T)2.0*z*z;
    r[0][1] = (T)2.0*x*y - (T)2.0*s*z;
    r[0][2] = (T)2.0*x*z + (T)2.0*s*y;
    r[1][0] = (T)2.0*x*y + (T)2.0*s*z;
    r[1][1] = (T)1.0 - (T)2.0*x*x - (T)2.0*z*z;
    r[1][2] = (T)2.0*y*z - (T)2.0*s*x;
    r[2][0] = (T)2.0*x*z - (T)2.0*s*y;
    r[2][1] = (T)2.0*y*z + (T)2.0*s*x;
    r[2][2] = (T)1.0 - (T)2.0*x*x - (T)2.0*y*y;
}


/**
ベクトルを回転させる場合の回転行列を求める．
同じ回転を座標軸の回転として扱うには，共役クォータニオンの getRotMatrix() を呼ぶ．@n
n が 1 でない場合（従来の条件），又は実際のノルムが 1 でない場合（n のキャッシュが誤っている場合）は，自分自身を正規化する．
無効な回転 (c<0) の場合は単位行列を返す（自分自身は変更しない．以前は c を無視して成分の回転行列を返していた）．
メモリを確保できない場合は空のマトリックスを返す．
*/
template <typename T> Matrix<T>  Quaternion<T>::getRotMatrix()
{
    Matrix<T> mtx(2, 3, 3);    // 2次元マトリックス, 3x3

    Quaternion<T> q;           // 無効な回転は単位回転
    if (c>=(T)0.0) {
        if (n!=(T)1.0 || !_is_unit_norm()) normalize();
        q = *this;
    }
    if (mtx.mx==NULL) return mtx;

    T r[3][3];
    _QuaternionRotMatrix3(q, r);
    for (int i=0; i<3; i++) {
        for (int j=0; j<3; j++) mtx.element(i+1, j+1) = r[i][j];
    }

    return mtx;
}


/// Exec Rotation  qv(~q)．ノルムが 1 でない場合は正規化したクォータニオンで回転する．
/// 無効な回転 (c<0) の場合は座標を変えない（単位回転）．
/// 結果の n は計算し直す．c は v と q の小さい方（無効な回転，v.c<0 の場合は負），d は v の値（VectorRotation() と同じ）．
template <typename T> Vector<T>  Quaternion<T>::execRotation(Vector<T> v)
{
    double cc = Min(v.c, (double)c);
    if (c<(T)0.0) return Vector<T>(v.x, v.y, v.z, 0.0, cc, v.d);

    Vector<T> w = v;
    if (w.c<0.0) w.c = 1.0;     // 一般の四元数の積は c<0 で無効 (init(-1)) になるので，回転の計算には v.c を使わない
    Quaternion<T> q   = _rotation_quaternion();
    Quaternion<T> inv = ~q;
    Quaternion<T> qut =  q*(w*inv);
    Vector<T> vct = qut.getVector();
    vct.c = cc;
    vct.d = v.d;

    return vct;
}


/// Exec Inv Rotation  (~q)vq．正規化，無効な回転，結果の n, c, d の扱いは execRotation() と同じ．
template <typename T> Vector<T>  Quaternion<T>::execInvRotation(Vector<T> v)
{
    double cc = Min(v.c, (double)c);
    if (c<(T)0.0) return Vector<T>(v.x, v.y, v.z, 0.0, cc, v.d);

    Vector<T> w = v;
    if (w.c<0.0) w.c = 1.0;
    Quaternion<T> q   = _rotation_quaternion();
    Quaternion<T> inv = ~q;
    Quaternion<T> qut =  inv*(w*q);
    Vector<T> vct = qut.getVector();
    vct.c = cc;
    vct.d = v.d;

    return vct;
}



/////////////////////////////////////////////////////////////////////////////////////////////////////////////
// 回転行列，オイラー角
//
//   オイラー角の角度は全て右手系の正の方向が基準
//   オイラー角ベクトルの成分は演算順
//   固定座標（ベクトルの計算）
//

// ExtEuler -> Rotation Matrix
//
/// 固定座標の X, Y, Z 軸の順に回転するオイラー角（ラジアン．成分は回転の順）を，3x3 の回転行列に変換する．要 Matrix::free()．
template <typename T> Matrix<T>  ExtEulerXYZ2RotMatrix(Vector<T> eul)
{
    Matrix<T> mtx(2, 3, 3);

    T sinx = (T)sin(eul.element1());
    T cosx = (T)cos(eul.element1());
    T siny = (T)sin(eul.element2());
    T cosy = (T)cos(eul.element2());
    T sinz = (T)sin(eul.element3());
    T cosz = (T)cos(eul.element3());

    mtx.element(1, 1) =  cosy*cosz;
    mtx.element(1, 2) =  sinx*siny*cosz - cosx*sinz;
    mtx.element(1, 3) =  cosx*siny*cosz + sinx*sinz;
    mtx.element(2, 1) =  cosy*sinz;
    mtx.element(2, 2) =  sinx*siny*sinz + cosx*cosz;
    mtx.element(2, 3) =  cosx*siny*sinz - sinx*cosz;
    mtx.element(3, 1) = -siny;
    mtx.element(3, 2) =  sinx*cosy;
    mtx.element(3, 3) =  cosx*cosy;

    return mtx;
}


/// 固定座標の Z, Y, X 軸の順に回転するオイラー角（ラジアン．成分は回転の順）を，3x3 の回転行列に変換する．要 Matrix::free()．
template <typename T> Matrix<T>  ExtEulerZYX2RotMatrix(Vector<T> eul)
{
    Matrix<T> mtx(2, 3, 3);

    T sinz = (T)sin(eul.element1());
    T cosz = (T)cos(eul.element1());
    T siny = (T)sin(eul.element2());
    T cosy = (T)cos(eul.element2());
    T sinx = (T)sin(eul.element3());
    T cosx = (T)cos(eul.element3());

    mtx.element(1, 1) =  cosy*cosz;
    mtx.element(1, 2) = -cosy*sinz;
    mtx.element(1, 3) =  siny;
    mtx.element(2, 1) =  sinx*siny*cosz + cosx*sinz;
    mtx.element(2, 2) = -sinx*siny*sinz + cosx*cosz;
    mtx.element(2, 3) = -sinx*cosy;
    mtx.element(3, 1) = -cosx*siny*cosz + sinx*sinz;
    mtx.element(3, 2) =  cosx*siny*sinz + sinx*cosz;
    mtx.element(3, 3) =  cosx*cosy;

    return mtx;
}


/// 固定座標の X, Z, Y 軸の順に回転するオイラー角（ラジアン．成分は回転の順）を，3x3 の回転行列に変換する．要 Matrix::free()．
template <typename T> Matrix<T>  ExtEulerXZY2RotMatrix(Vector<T> eul)
{
    Matrix<T> mtx(2, 3, 3);

    T sinx = (T)sin(eul.element1());
    T cosx = (T)cos(eul.element1());
    T sinz = (T)sin(eul.element2());
    T cosz = (T)cos(eul.element2());
    T siny = (T)sin(eul.element3());
    T cosy = (T)cos(eul.element3());

    mtx.element(1, 1) =  cosy*cosz;
    mtx.element(1, 2) = -cosx*cosy*sinz + sinx*siny;
    mtx.element(1, 3) =  sinx*cosy*sinz + cosx*siny;
    mtx.element(2, 1) =  sinz;
    mtx.element(2, 2) =  cosx*cosz;
    mtx.element(2, 3) = -sinx*cosz;
    mtx.element(3, 1) = -siny*cosz;
    mtx.element(3, 2) =  cosx*siny*sinz + sinx*cosy;
    mtx.element(3, 3) = -sinx*siny*sinz + cosx*cosy;

    return mtx;
}


/// 固定座標の Y, Z, X 軸の順に回転するオイラー角（ラジアン．成分は回転の順）を，3x3 の回転行列に変換する．要 Matrix::free()．
template <typename T> Matrix<T>  ExtEulerYZX2RotMatrix(Vector<T> eul)
{
    Matrix<T> mtx(2, 3, 3);

    T siny = (T)sin(eul.element1());
    T cosy = (T)cos(eul.element1());
    T sinz = (T)sin(eul.element2());
    T cosz = (T)cos(eul.element2());
    T sinx = (T)sin(eul.element3());
    T cosx = (T)cos(eul.element3());

    mtx.element(1, 1) =  cosy*cosz;
    mtx.element(1, 2) = -sinz;
    mtx.element(1, 3) =  siny*cosz;
    mtx.element(2, 1) =  cosx*cosy*sinz + sinx*siny;
    mtx.element(2, 2) =  cosx*cosz;
    mtx.element(2, 3) =  cosx*siny*sinz - sinx*cosy;
    mtx.element(3, 1) =  sinx*cosy*sinz - cosx*siny;
    mtx.element(3, 2) =  sinx*cosz;
    mtx.element(3, 3) =  sinx*siny*sinz + cosx*cosy;

    return mtx;
}


/// 固定座標の Z, X, Y 軸の順に回転するオイラー角（ラジアン．成分は回転の順）を，3x3 の回転行列に変換する．要 Matrix::free()．
template <typename T> Matrix<T>  ExtEulerZXY2RotMatrix(Vector<T> eul)
{
    Matrix<T> mtx(2, 3, 3);

    T sinz = (T)sin(eul.element1());
    T cosz = (T)cos(eul.element1());
    T sinx = (T)sin(eul.element2());
    T cosx = (T)cos(eul.element2());
    T siny = (T)sin(eul.element3());
    T cosy = (T)cos(eul.element3());

    mtx.element(1, 1) =  sinx*siny*sinz + cosy*cosz;
    mtx.element(1, 2) =  sinx*siny*cosz - cosy*sinz;
    mtx.element(1, 3) =  cosx*siny;
    mtx.element(2, 1) =  cosx*sinz;
    mtx.element(2, 2) =  cosx*cosz;
    mtx.element(2, 3) = -sinx;
    mtx.element(3, 1) =  sinx*cosy*sinz - siny*cosz;
    mtx.element(3, 2) =  sinx*cosy*cosz + siny*sinz;
    mtx.element(3, 3) =  cosx*cosy;
    
    return mtx;
}


/// 固定座標の Y, X, Z 軸の順に回転するオイラー角（ラジアン．成分は回転の順）を，3x3 の回転行列に変換する．要 Matrix::free()．
template <typename T> Matrix<T>  ExtEulerYXZ2RotMatrix(Vector<T> eul)
{
    Matrix<T> mtx(2, 3, 3);

    T siny = (T)sin(eul.element1());
    T cosy = (T)cos(eul.element1());
    T sinx = (T)sin(eul.element2());
    T cosx = (T)cos(eul.element2());
    T sinz = (T)sin(eul.element3());
    T cosz = (T)cos(eul.element3());

    mtx.element(1, 1) = -sinx*siny*sinz + cosy*cosz;
    mtx.element(1, 2) = -cosx*sinz;
    mtx.element(1, 3) =  sinx*cosy*sinz + siny*cosz;
    mtx.element(2, 1) =  sinx*siny*cosz + cosy*sinz;
    mtx.element(2, 2) =  cosx*cosz;
    mtx.element(2, 3) = -sinx*cosy*cosz + siny*sinz;
    mtx.element(3, 1) = -cosx*siny;
    mtx.element(3, 2) =  sinx;
    mtx.element(3, 3) =  cosx*cosy;

    return mtx;
}


// Rotation Matrix Elements -> ExtEuler
// vct の出力規約は Quaternion2ExtEuler と同じ．
//
/**
<code>template &lt;typename T&gt; Vector&lt;T&gt;  RotMatrixElements2ExtEulerXYZ(T m11, T m12, T m13, T m21, T m31, T m32, T m33, Vector&lt;T&gt;* vct=NULL)</code>

回転行列の要素 mij（i 行 j 列）を，固定座標の X, Y, Z 軸の順に回転するオイラー角（ラジアン．成分は回転の順）に変換する．
解は 2つある．vct（2要素以上の配列）を指定すると vct[0] に戻り値と同じ解，vct[1] にもう一つの解が入る．変換できない場合は，信頼度 c が負．
*/
template <typename T> Vector<T>  RotMatrixElements2ExtEulerXYZ(T m11, T m12, T m13, T m21, T m31, T m32, T m33, Vector<T>* vct=NULL)
{
    Vector<T> eul((T)0.0, (T)0.0, (T)0.0, (T)0.0, -(T)1.0);
    Vector<T> ev[2];
    T arctang;

    const T roundoff = (T)4.0 * std::numeric_limits<T>::epsilon();
    if (!std::isfinite(m31) || Xabs(m31) > (T)1.0 + roundoff) return eul;

    // These two entries retain the cosine even when the sine rounds to ±1.
    const T middleCos = (T)std::hypot(m32, m33);
    if (middleCos <= Zero_Eps || middleCos <= roundoff) {
        if (m31 > (T)0.0) {              // m31==1.0
            ev[0].y = ev[1].y = -(T)PI_DIV2;
            ev[0].z = (T)0.0;
            ev[1].z = (T)PI_DIV2;
            arctang = (T)atan2(-m12, -m13);
            ev[0].x = arctang - ev[0].z;
            ev[1].x = arctang - ev[1].z;
        }
        else {                                  // m31==-1.0
            ev[0].y = ev[1].y = (T)PI_DIV2;
            ev[0].z = (T)0.0;
            ev[1].z = (T)PI_DIV2;
            arctang = (T)atan2(m12, m13);
            ev[0].x = arctang + ev[0].z;
            ev[1].x = arctang + ev[1].z;
        }
    }

    else {
        ev[0].y = (T)std::atan2(-m31, middleCos);
        if (ev[0].y>=(T)0.0) ev[1].y =   (T)PI - ev[0].y;    // 別解
        else                   ev[1].y = - (T)PI - ev[0].y;

        ev[0].x = (T)atan2(m32, m33);
        ev[0].z = (T)atan2(m21, m11);

        if (ev[0].x>=(T)0.0) ev[1].x = ev[0].x - (T)PI;
        else                 ev[1].x = ev[0].x + (T)PI;
        if (ev[0].z>=(T)0.0) ev[1].z = ev[0].z - (T)PI;
        else                 ev[1].z = ev[0].z + (T)PI;
    }

    //
    // XYZ
    if (vct!=NULL) {
        vct[0].set(ev[0].x, ev[0].y, ev[0].z);
        vct[1].set(ev[1].x, ev[1].y, ev[1].z);
    }
    eul.set(ev[0].x, ev[0].y, ev[0].z);

    return eul;
}


/**
<code>template &lt;typename T&gt; Vector&lt;T&gt;  RotMatrixElements2ExtEulerZYX(T m11, T m12, T m13, T m21, T m23, T m31, T m33, Vector&lt;T&gt;* vct=NULL)</code>

回転行列の要素 mij（i 行 j 列）を，固定座標の Z, Y, X 軸の順に回転するオイラー角（ラジアン．成分は回転の順）に変換する．
解は 2つある．vct（2要素以上の配列）を指定すると vct[0] に戻り値と同じ解，vct[1] にもう一つの解が入る．変換できない場合は，信頼度 c が負．
*/
template <typename T> Vector<T>  RotMatrixElements2ExtEulerZYX(T m11, T m12, T m13, T m21, T m23, T m31, T m33, Vector<T>* vct=NULL)
{
    Vector<T> eul((T)0.0, (T)0.0, (T)0.0, (T)0.0, -(T)1.0);
    Vector<T> ev[2];
    T arctang;

    const T roundoff = (T)4.0 * std::numeric_limits<T>::epsilon();
    if (!std::isfinite(m13) || Xabs(m13) > (T)1.0 + roundoff) return eul;

    // These two entries retain the cosine even when the sine rounds to ±1.
    const T middleCos = (T)std::hypot(m23, m33);
    if (middleCos <= Zero_Eps || middleCos <= roundoff) {
        if (m13 > (T)0.0) {           // m13==1.0
            ev[0].y = ev[1].y = (T)PI_DIV2;
            ev[0].z = (T)0.0;
            ev[1].z = (T)PI_DIV2;
            arctang = (T)atan2(m21, -m31);
            ev[0].x = (T)arctang - ev[0].z;
            ev[1].x = (T)arctang - ev[1].z;
        }
        else {                                  // m13==-1.0
            ev[0].y = ev[1].y = -(T)PI_DIV2;
            ev[0].z = (T)0.0;
            ev[1].z = (T)PI_DIV2;
            arctang = (T)atan2(-m21, m31);
            ev[0].x = (T)arctang + ev[0].z;
            ev[1].x = (T)arctang + ev[1].z;
        }
    }

    else {
        ev[0].y = (T)std::atan2(m13, middleCos);
        if (ev[0].y>=0.0) ev[1].y =  (T)PI - ev[0].y;
        else              ev[1].y = -(T)PI - ev[0].y;

        ev[0].x = atan2(-m23, m33);
        ev[0].z = atan2(-m12, m11);

        if (ev[0].x>=(T)0.0) ev[1].x = ev[0].x - (T)PI;
        else                 ev[1].x = ev[0].x + (T)PI;
        if (ev[0].z>=(T)0.0) ev[1].z = ev[0].z - (T)PI;
        else                 ev[1].z = ev[0].z + (T)PI;
    }

    //
    // ZYX
    if (vct!=NULL) {
        vct[0].set(ev[0].z, ev[0].y, ev[0].x);
        vct[1].set(ev[1].z, ev[1].y, ev[1].x);
    }
    eul.set(ev[0].z, ev[0].y, ev[0].x);

    return eul;
}


/**
<code>template &lt;typename T&gt; Vector&lt;T&gt;  RotMatrixElements2ExtEulerXZY(T m11, T m12, T m13, T m21, T m22, T m23, T m31, Vector&lt;T&gt;* vct=NULL)</code>

回転行列の要素 mij（i 行 j 列）を，固定座標の X, Z, Y 軸の順に回転するオイラー角（ラジアン．成分は回転の順）に変換する．
解は 2つある．vct（2要素以上の配列）を指定すると vct[0] に戻り値と同じ解，vct[1] にもう一つの解が入る．変換できない場合は，信頼度 c が負．
*/
template <typename T> Vector<T>  RotMatrixElements2ExtEulerXZY(T m11, T m12, T m13, T m21, T m22, T m23, T m31, Vector<T>* vct=NULL)
{
    Vector<T> eul((T)0.0, (T)0.0, (T)0.0, (T)0.0, -(T)1.0);
    Vector<T> ev[2];
    T arctang;

    const T roundoff = (T)4.0 * std::numeric_limits<T>::epsilon();
    if (!std::isfinite(m21) || Xabs(m21) > (T)1.0 + roundoff) return eul;

    // These two entries retain the cosine even when the sine rounds to ±1.
    const T middleCos = (T)std::hypot(m23, m22);
    if (middleCos <= Zero_Eps || middleCos <= roundoff) {
        if (m21 > (T)0.0) {           // m21==1.0
            ev[0].z = ev[1].z = (T)PI_DIV2;
            ev[0].y = (T)0.0;
            ev[1].y = (T)PI_DIV2;
            arctang = (T)atan2(m13, -m12);
            ev[0].x = arctang - ev[0].y;
            ev[1].x = arctang - ev[1].y;
        }
        else {                                  // m21==-1.0
            ev[0].z = ev[1].z = -(T)PI_DIV2;
            ev[0].y = (T)0.0;
            ev[1].y = (T)PI_DIV2;
            arctang = (T)atan2(-m13, m12);
            ev[0].x = arctang + ev[0].y;
            ev[1].x = arctang + ev[1].y;
        }
    }

    else {
        ev[0].z = (T)std::atan2(m21, middleCos);
        if (ev[0].z>=(T)0.0) ev[1].z =  (T)PI - ev[0].z;
        else                 ev[1].z = -(T)PI - ev[0].z;

        ev[0].x = (T)atan2(-m23, m22);
        ev[0].y = (T)atan2(-m31, m11);

        if (ev[0].x>=(T)0.0) ev[1].x = ev[0].x - (T)PI;
        else                 ev[1].x = ev[0].x + (T)PI;
        if (ev[0].y>=(T)0.0) ev[1].y = ev[0].y - (T)PI;
        else                 ev[1].y = ev[0].y + (T)PI;
    }

    //
    // XZY
    if (vct!=NULL) {
        vct[0].set(ev[0].x, ev[0].z, ev[0].y);
        vct[1].set(ev[1].x, ev[1].z, ev[1].y);
    }
    eul.set(ev[0].x, ev[0].z, ev[0].y);

    return eul;
}


/**
<code>template &lt;typename T&gt; Vector&lt;T&gt;  RotMatrixElements2ExtEulerYZX(T m11, T m12, T m13, T m21, T m22, T m31, T m32, Vector&lt;T&gt;* vct=NULL)</code>

回転行列の要素 mij（i 行 j 列）を，固定座標の Y, Z, X 軸の順に回転するオイラー角（ラジアン．成分は回転の順）に変換する．
解は 2つある．vct（2要素以上の配列）を指定すると vct[0] に戻り値と同じ解，vct[1] にもう一つの解が入る．変換できない場合は，信頼度 c が負．
*/
template <typename T> Vector<T>  RotMatrixElements2ExtEulerYZX(T m11, T m12, T m13, T m21, T m22, T m31, T m32, Vector<T>* vct=NULL)
{
    Vector<T> eul((T)0.0, (T)0.0, (T)0.0, (T)0.0, -(T)1.0);
    Vector<T> ev[2];
    T arctang;

    const T roundoff = (T)4.0 * std::numeric_limits<T>::epsilon();
    if (!std::isfinite(m12) || Xabs(m12) > (T)1.0 + roundoff) return eul;

    // These two entries retain the cosine even when the sine rounds to ±1.
    const T middleCos = (T)std::hypot(m32, m22);
    if (middleCos <= Zero_Eps || middleCos <= roundoff) {
        if (m12 > (T)0.0) {                 // m12==1.0
            ev[0].z = ev[1].z = -(T)PI_DIV2;
            ev[0].y = (T)0.0;
            ev[1].y = (T)PI_DIV2;
            arctang = (T)atan2(-m31, -m21);
            ev[0].x = arctang - ev[0].y;
            ev[1].x = arctang - ev[1].y;
        }
        else {                                  // m12==-1.0
            ev[0].z = ev[1].z = (T)PI_DIV2;
            ev[0].y = (T)0.0;
            ev[1].y = (T)PI_DIV2;
            arctang = (T)atan2(m31, m21);
            ev[0].x = arctang + ev[0].y;
            ev[1].x = arctang + ev[1].y;
        }
    }

    else {
        ev[0].z = (T)std::atan2(-m12, middleCos);
        if (ev[0].z>=0.0) ev[1].z =  (T)PI - ev[0].z;
        else              ev[1].z = -(T)PI - ev[0].z;

        ev[0].x = (T)atan2(m32, m22);
        ev[0].y = (T)atan2(m13, m11);

        if (ev[0].x>=(T)0.0) ev[1].x = ev[0].x - (T)PI;
        else                 ev[1].x = ev[0].x + (T)PI;
        if (ev[0].y>=(T)0.0) ev[1].y = ev[0].y - (T)PI;
        else                 ev[1].y = ev[0].y + (T)PI;
    }

    //
    // YZX
    if (vct!=NULL) {
        vct[0].set(ev[0].y, ev[0].z, ev[0].x);
        vct[1].set(ev[1].y, ev[1].z, ev[1].x);
    }
    eul.set(ev[0].y, ev[0].z, ev[0].x);

    return eul;
}


/**
<code>template &lt;typename T&gt; Vector&lt;T&gt;  RotMatrixElements2ExtEulerYXZ(T m12, T m21, T m22, T m23, T m31, T m32, T m33, Vector&lt;T&gt;* vct=NULL)</code>

回転行列の要素 mij（i 行 j 列）を，固定座標の Y, X, Z 軸の順に回転するオイラー角（ラジアン．成分は回転の順）に変換する．
解は 2つある．vct（2要素以上の配列）を指定すると vct[0] に戻り値と同じ解，vct[1] にもう一つの解が入る．変換できない場合は，信頼度 c が負．
*/
template <typename T> Vector<T>  RotMatrixElements2ExtEulerYXZ(T m12, T m21, T m22, T m23, T m31, T m32, T m33, Vector<T>* vct=NULL)
{
    Vector<T> eul((T)0.0, (T)0.0, (T)0.0, (T)0.0, -(T)1.0);
    Vector<T> ev[2];
    T arctang;

    const T roundoff = (T)4.0 * std::numeric_limits<T>::epsilon();
    if (!std::isfinite(m32) || Xabs(m32) > (T)1.0 + roundoff) return eul;

    // These two entries retain the cosine even when the sine rounds to ±1.
    const T middleCos = (T)std::hypot(m31, m33);
    if (middleCos <= Zero_Eps || middleCos <= roundoff) {
        if (m32 > (T)0.0) {           // m32==1.0
            ev[0].x = ev[1].x = (T)PI_DIV2;
            ev[0].z = (T)0.0;
            ev[1].z = (T)PI_DIV2;
            arctang = (T)atan2(m21, -m23);
            ev[0].y = arctang - ev[0].z;
            ev[1].y = arctang - ev[1].z;
        }
        else {                                  // m32==-1.0
            ev[0].x = ev[1].x = -(T)PI_DIV2;
            ev[0].z = (T)0.0;
            ev[1].z = (T)PI_DIV2;
            arctang = (T)atan2(-m21, m23);
            ev[0].y = arctang + ev[0].z;
            ev[1].y = arctang + ev[1].z;
        }
    }

    else {
        ev[0].x = (T)std::atan2(m32, middleCos);
        if (ev[0].x>=0.0) ev[1].x =  (T)PI - ev[0].x;
        else              ev[1].x = -(T)PI - ev[0].x;

        ev[0].y = (T)atan2(-m31, m33);
        ev[0].z = (T)atan2(-m12, m22);

        if (ev[0].y>=(T)0.0) ev[1].y = ev[0].y - (T)PI;
        else                 ev[1].y = ev[0].y + (T)PI;
        if (ev[0].z>=(T)0.0) ev[1].z = ev[0].z - (T)PI;
        else                 ev[1].z = ev[0].z + (T)PI;
    }

    //
    // YXZ
    if (vct!=NULL) {
        vct[0].set(ev[0].y, ev[0].x, ev[0].z);
        vct[1].set(ev[1].y, ev[1].x, ev[1].z);
    }
    eul.set(ev[0].y, ev[0].x, ev[0].z);

    return eul;
}


/**
<code>template &lt;typename T&gt; Vector&lt;T&gt;  RotMatrixElements2ExtEulerZXY(T m12, T m13, T m21, T m22, T m23, T m32, T m33, Vector&lt;T&gt;* vct=NULL)</code>

回転行列の要素 mij（i 行 j 列）を，固定座標の Z, X, Y 軸の順に回転するオイラー角（ラジアン．成分は回転の順）に変換する．
解は 2つある．vct（2要素以上の配列）を指定すると vct[0] に戻り値と同じ解，vct[1] にもう一つの解が入る．変換できない場合は，信頼度 c が負．
*/
template <typename T> Vector<T>  RotMatrixElements2ExtEulerZXY(T m12, T m13, T m21, T m22, T m23, T m32, T m33, Vector<T>* vct=NULL)
{
    Vector<T> eul((T)0.0, (T)0.0, (T)0.0, (T)0.0, -(T)1.0);
    Vector<T> ev[2];
    T arctang;

    const T roundoff = (T)4.0 * std::numeric_limits<T>::epsilon();
    if (!std::isfinite(m23) || Xabs(m23) > (T)1.0 + roundoff) return eul;

    // These two entries retain the cosine even when the sine rounds to ±1.
    const T middleCos = (T)std::hypot(m13, m33);
    if (middleCos <= Zero_Eps || middleCos <= roundoff) {
        if (m23 > (T)0.0) {           // m23==1.0
            ev[0].x = ev[1].x = -(T)PI_DIV2;
            ev[0].z = (T)0.0;
            ev[1].z = (T)PI_DIV2;
            arctang = (T)atan2(-m12, -m32);
            ev[0].y = arctang - ev[0].z;
            ev[1].y = arctang - ev[1].z;
        }
        else {                                  // m23==-1.0
            ev[0].x = ev[1].x = (T)PI_DIV2;
            ev[0].z = (T)0.0;
            ev[1].z = (T)PI_DIV2;
            arctang = (T)atan2(m12, m32);
            ev[0].y = arctang + ev[0].z;
            ev[1].y = arctang + ev[1].z;
        }
    }

    else {
        ev[0].x = (T)std::atan2(-m23, middleCos);
        if (ev[0].x>=(T)0.0) ev[1].x =  (T)PI - ev[0].x;
        else                 ev[1].x = -(T)PI - ev[0].x;

        ev[0].y = (T)atan2(m13, m33);
        ev[0].z = (T)atan2(m21, m22);

        if (ev[0].y>=(T)0.0) ev[1].y = ev[0].y - (T)PI;
        else                 ev[1].y = ev[0].y + (T)PI;
        if (ev[0].z>=(T)0.0) ev[1].z = ev[0].z - (T)PI;
        else                 ev[1].z = ev[0].z + (T)PI;
    }

    //
    // ZXY
    if (vct!=NULL) {
        vct[0].set(ev[0].z, ev[0].x, ev[0].y);
        vct[1].set(ev[1].z, ev[1].x, ev[1].y);
    }
    eul.set(ev[0].z, ev[0].x, ev[0].y);

    return eul;
}


// Rotation Matrix -> ExtEuler
//
// mtx は 3x3 以上の 2次元マトリックスで，使う要素が有限でなければならない．そうでない場合（空のマトリックスなど）は
// 失敗 (c=-1 の零ベクトル) を返し，vct は変更しない．直交性 (det=+1) は検査しない（回転行列でない行列の結果は保証しない）．
//
template <typename T> inline bool  _RotMatrixValid3x3(const Matrix<T>& mtx)
{
    if (mtx.n!=2 || mtx.sz==NULL || mtx.mx==NULL || mtx.sz[0]<3 || mtx.sz[1]<3) return false;
    for (int i=0; i<3; i++) {
        for (int j=0; j<3; j++) if (!std::isfinite((double)mtx.mx[i*mtx.sz[1]+j])) return false;
    }
    return true;
}


/**
<code>template &lt;typename T&gt; Vector&lt;T&gt;  RotMatrix2ExtEulerXYZ(Matrix&lt;T&gt; mtx, Vector&lt;T&gt;* vct=NULL)</code>

3x3 以上の回転行列 mtx を，固定座標の X, Y, Z 軸の順に回転するオイラー角（ラジアン．成分は回転の順）に変換する．
解は 2つある．vct（2要素以上の配列）を指定すると vct[0] に戻り値と同じ解，vct[1] にもう一つの解が入る．変換できない場合は，信頼度 c が負．
*/
template <typename T> Vector<T>  RotMatrix2ExtEulerXYZ(Matrix<T> mtx, Vector<T>* vct=NULL)
{
    if (!_RotMatrixValid3x3(mtx)) return Vector<T>((T)0.0, (T)0.0, (T)0.0, (T)0.0, -(T)1.0);
    T m11 = mtx.element(1, 1);
    T m12 = mtx.element(1, 2);
    T m13 = mtx.element(1, 3);
    T m21 = mtx.element(2, 1);
    T m31 = mtx.element(3, 1);
    T m32 = mtx.element(3, 2);
    T m33 = mtx.element(3, 3);

    Vector<T> eul = RotMatrixElements2ExtEulerXYZ<T>(m11, m12, m13, m21, m31, m32, m33, vct);

    return eul;
}


/**
<code>template &lt;typename T&gt; Vector&lt;T&gt;  RotMatrix2ExtEulerZYX(Matrix&lt;T&gt; mtx, Vector&lt;T&gt;* vct=NULL)</code>

3x3 以上の回転行列 mtx を，固定座標の Z, Y, X 軸の順に回転するオイラー角（ラジアン．成分は回転の順）に変換する．
解は 2つある．vct（2要素以上の配列）を指定すると vct[0] に戻り値と同じ解，vct[1] にもう一つの解が入る．変換できない場合は，信頼度 c が負．
*/
template <typename T> Vector<T>  RotMatrix2ExtEulerZYX(Matrix<T> mtx, Vector<T>* vct=NULL)
{
    if (!_RotMatrixValid3x3(mtx)) return Vector<T>((T)0.0, (T)0.0, (T)0.0, (T)0.0, -(T)1.0);
    T m11 = mtx.element(1, 1);
    T m12 = mtx.element(1, 2);
    T m13 = mtx.element(1, 3);
    T m21 = mtx.element(2, 1);
    T m23 = mtx.element(2, 3);
    T m31 = mtx.element(3, 1);
    T m33 = mtx.element(3, 3);

    Vector<T> eul = RotMatrixElements2ExtEulerZYX<T>(m11, m12, m13, m21, m23, m31, m33, vct);

    return eul;
}


/**
<code>template &lt;typename T&gt; Vector&lt;T&gt;  RotMatrix2ExtEulerXZY(Matrix&lt;T&gt; mtx, Vector&lt;T&gt;* vct=NULL)</code>

3x3 以上の回転行列 mtx を，固定座標の X, Z, Y 軸の順に回転するオイラー角（ラジアン．成分は回転の順）に変換する．
解は 2つある．vct（2要素以上の配列）を指定すると vct[0] に戻り値と同じ解，vct[1] にもう一つの解が入る．変換できない場合は，信頼度 c が負．
*/
template <typename T> Vector<T>  RotMatrix2ExtEulerXZY(Matrix<T> mtx, Vector<T>* vct=NULL)
{
    if (!_RotMatrixValid3x3(mtx)) return Vector<T>((T)0.0, (T)0.0, (T)0.0, (T)0.0, -(T)1.0);
    T m11 = mtx.element(1, 1);
    T m12 = mtx.element(1, 2);
    T m13 = mtx.element(1, 3);
    T m21 = mtx.element(2, 1);
    T m22 = mtx.element(2, 2);
    T m23 = mtx.element(2, 3);
    T m31 = mtx.element(3, 1);

    Vector<T> eul = RotMatrixElements2ExtEulerXZY<T>(m11, m12, m13, m21, m22, m23, m31, vct);

    return eul;
}


/**
<code>template &lt;typename T&gt; Vector&lt;T&gt;  RotMatrix2ExtEulerYZX(Matrix&lt;T&gt; mtx, Vector&lt;T&gt;* vct=NULL)</code>

3x3 以上の回転行列 mtx を，固定座標の Y, Z, X 軸の順に回転するオイラー角（ラジアン．成分は回転の順）に変換する．
解は 2つある．vct（2要素以上の配列）を指定すると vct[0] に戻り値と同じ解，vct[1] にもう一つの解が入る．変換できない場合は，信頼度 c が負．
*/
template <typename T> Vector<T>  RotMatrix2ExtEulerYZX(Matrix<T> mtx, Vector<T>* vct=NULL)
{
    if (!_RotMatrixValid3x3(mtx)) return Vector<T>((T)0.0, (T)0.0, (T)0.0, (T)0.0, -(T)1.0);
    T m11 = mtx.element(1, 1);
    T m12 = mtx.element(1, 2);
    T m13 = mtx.element(1, 3);
    T m21 = mtx.element(2, 1);
    T m22 = mtx.element(2, 2);
    T m31 = mtx.element(3, 1);
    T m32 = mtx.element(3, 2);

    Vector<T> eul = RotMatrixElements2ExtEulerYZX<T>(m11, m12, m13, m21, m22, m31, m32, vct);

    return eul;
}


/**
<code>template &lt;typename T&gt; Vector&lt;T&gt;  RotMatrix2ExtEulerYXZ(Matrix&lt;T&gt; mtx, Vector&lt;T&gt;* vct=NULL)</code>

3x3 以上の回転行列 mtx を，固定座標の Y, X, Z 軸の順に回転するオイラー角（ラジアン．成分は回転の順）に変換する．
解は 2つある．vct（2要素以上の配列）を指定すると vct[0] に戻り値と同じ解，vct[1] にもう一つの解が入る．変換できない場合は，信頼度 c が負．
*/
template <typename T> Vector<T>  RotMatrix2ExtEulerYXZ(Matrix<T> mtx, Vector<T>* vct=NULL)
{
    if (!_RotMatrixValid3x3(mtx)) return Vector<T>((T)0.0, (T)0.0, (T)0.0, (T)0.0, -(T)1.0);
    T m12 = mtx.element(1, 2);
    T m21 = mtx.element(2, 1);
    T m22 = mtx.element(2, 2);
    T m23 = mtx.element(2, 3);
    T m31 = mtx.element(3, 1);
    T m32 = mtx.element(3, 2);
    T m33 = mtx.element(3, 3);

    Vector<T> eul = RotMatrixElements2ExtEulerYXZ<T>(m12, m21, m22, m23, m31, m32, m33, vct);

    return eul;
}


/**
<code>template &lt;typename T&gt; Vector&lt;T&gt;  RotMatrix2ExtEulerZXY(Matrix&lt;T&gt; mtx, Vector&lt;T&gt;* vct=NULL)</code>

3x3 以上の回転行列 mtx を，固定座標の Z, X, Y 軸の順に回転するオイラー角（ラジアン．成分は回転の順）に変換する．
解は 2つある．vct（2要素以上の配列）を指定すると vct[0] に戻り値と同じ解，vct[1] にもう一つの解が入る．変換できない場合は，信頼度 c が負．
*/
template <typename T> Vector<T>  RotMatrix2ExtEulerZXY(Matrix<T> mtx, Vector<T>* vct=NULL)
{
    if (!_RotMatrixValid3x3(mtx)) return Vector<T>((T)0.0, (T)0.0, (T)0.0, (T)0.0, -(T)1.0);
    T m12 = mtx.element(1, 2);
    T m13 = mtx.element(1, 3);
    T m21 = mtx.element(2, 1);
    T m22 = mtx.element(2, 2);
    T m23 = mtx.element(2, 3);
    T m32 = mtx.element(3, 2);
    T m33 = mtx.element(3, 3);

    Vector<T> eul = RotMatrixElements2ExtEulerZXY<T>(m12, m13, m21, m22, m23, m32, m33, vct);

    return eul;
}


// Quaternion -> ExtEuler
//
//template <typename T> Vector<T>  Quaternion2ExtEulerXYZ(Quaternion<T> qut, Vector<T>* vct=NULL)
/**
<code>template &lt;typename T&gt; Vector&lt;T&gt;  Quaternion2ExtEulerXYZ(Quaternion&lt;T&gt; qut, Vector&lt;T&gt;* vct)</code>

クォータニオンを，固定座標の X, Y, Z 軸の順に回転するオイラー角（ラジアン．成分は回転の順）に変換する．
解は 2つある．vct（2要素以上の配列）を指定すると vct[0] に戻り値と同じ解，vct[1] にもう一つの解が入る．変換できない場合は，信頼度 c が負．
*/
template <typename T> Vector<T>  Quaternion2ExtEulerXYZ(Quaternion<T> qut, Vector<T>* vct)
{
    Matrix<T> mtx = qut.getRotMatrix();
    Vector<T> eul = RotMatrix2ExtEulerXYZ<T>(mtx, vct);
    mtx.free();

    return eul;
}


//template <typename T> Vector<T>  Quaternion2ExtEulerZYX(Quaternion<T> qut, Vector<T>* vct=NULL)
/**
<code>template &lt;typename T&gt; Vector&lt;T&gt;  Quaternion2ExtEulerZYX(Quaternion&lt;T&gt; qut, Vector&lt;T&gt;* vct)</code>

クォータニオンを，固定座標の Z, Y, X 軸の順に回転するオイラー角（ラジアン．成分は回転の順）に変換する．
解は 2つある．vct（2要素以上の配列）を指定すると vct[0] に戻り値と同じ解，vct[1] にもう一つの解が入る．変換できない場合は，信頼度 c が負．
*/
template <typename T> Vector<T>  Quaternion2ExtEulerZYX(Quaternion<T> qut, Vector<T>* vct)
{
    Matrix<T> mtx = qut.getRotMatrix();
    Vector<T> eul = RotMatrix2ExtEulerZYX(mtx, vct);
    mtx.free();

    return eul;
}


//template <typename T> Vector<T>  Quaternion2ExtEulerXZY(Quaternion<T> qut, Vector<T>* vct=NULL)
/**
<code>template &lt;typename T&gt; Vector&lt;T&gt;  Quaternion2ExtEulerXZY(Quaternion&lt;T&gt; qut, Vector&lt;T&gt;* vct)</code>

クォータニオンを，固定座標の X, Z, Y 軸の順に回転するオイラー角（ラジアン．成分は回転の順）に変換する．
解は 2つある．vct（2要素以上の配列）を指定すると vct[0] に戻り値と同じ解，vct[1] にもう一つの解が入る．変換できない場合は，信頼度 c が負．
*/
template <typename T> Vector<T>  Quaternion2ExtEulerXZY(Quaternion<T> qut, Vector<T>* vct)
{
    Matrix<T> mtx = qut.getRotMatrix();
    Vector<T> eul = RotMatrix2ExtEulerXZY(mtx, vct);
    mtx.free();

    return eul;
}


//template <typename T> Vector<T>  Quaternion2ExtEulerYZX(Quaternion<T> qut, Vector<T>* vct=NULL)
/**
<code>template &lt;typename T&gt; Vector&lt;T&gt;  Quaternion2ExtEulerYZX(Quaternion&lt;T&gt; qut, Vector&lt;T&gt;* vct)</code>

クォータニオンを，固定座標の Y, Z, X 軸の順に回転するオイラー角（ラジアン．成分は回転の順）に変換する．
解は 2つある．vct（2要素以上の配列）を指定すると vct[0] に戻り値と同じ解，vct[1] にもう一つの解が入る．変換できない場合は，信頼度 c が負．
*/
template <typename T> Vector<T>  Quaternion2ExtEulerYZX(Quaternion<T> qut, Vector<T>* vct)
{
    Matrix<T> mtx = qut.getRotMatrix();
    Vector<T> eul = RotMatrix2ExtEulerYZX(mtx, vct);
    mtx.free();

    return eul;
}


//template <typename T> Vector<T>  Quaternion2ExtEulerYXZ(Quaternion<T> qut, Vector<T>* vct=NULL)
/**
<code>template &lt;typename T&gt; Vector&lt;T&gt;  Quaternion2ExtEulerYXZ(Quaternion&lt;T&gt; qut, Vector&lt;T&gt;* vct)</code>

クォータニオンを，固定座標の Y, X, Z 軸の順に回転するオイラー角（ラジアン．成分は回転の順）に変換する．
解は 2つある．vct（2要素以上の配列）を指定すると vct[0] に戻り値と同じ解，vct[1] にもう一つの解が入る．変換できない場合は，信頼度 c が負．
*/
template <typename T> Vector<T>  Quaternion2ExtEulerYXZ(Quaternion<T> qut, Vector<T>* vct)
{
    Matrix<T> mtx = qut.getRotMatrix();
    Vector<T> eul = RotMatrix2ExtEulerYXZ(mtx, vct);
    mtx.free();

    return eul;
}


//template <typename T> Vector<T>  Quaternion2ExtEulerZXY(Quaternion<T> qut, Vector<T>* vct=NULL)
/**
<code>template &lt;typename T&gt; Vector&lt;T&gt;  Quaternion2ExtEulerZXY(Quaternion&lt;T&gt; qut, Vector&lt;T&gt;* vct)</code>

クォータニオンを，固定座標の Z, X, Y 軸の順に回転するオイラー角（ラジアン．成分は回転の順）に変換する．
解は 2つある．vct（2要素以上の配列）を指定すると vct[0] に戻り値と同じ解，vct[1] にもう一つの解が入る．変換できない場合は，信頼度 c が負．
*/
template <typename T> Vector<T>  Quaternion2ExtEulerZXY(Quaternion<T> qut, Vector<T>* vct)
{
    Matrix<T> mtx = qut.getRotMatrix();
    Vector<T> eul = RotMatrix2ExtEulerZXY(mtx, vct);
    mtx.free();

    return eul;
}


// Rotation Matrix -> Quaternion
//
// 回転行列 (3x3) からクォータニオンを直接求める (Shepperd の方法)．
// オイラー角を経由すると，ジンバルロック付近 (第2軸が ±90度付近) で行列の丸め誤差 (float 精度の入力など) が
// atan2 で増幅され，回転が大きくずれる．この方法はどの回転でも誤差を増幅しない．s>=0 の正規化されたクォータニオンを返す．
// 要素に有限でない値がある場合は，無効な単位クォータニオン (c=-1) を返す．
// 直交性 (det=+1) は検査しない．回転行列でない行列（スケール，せん断，鏡映を含む）の結果は回転として保証しない．
//
/// 回転行列の要素 mij（i 行 j 列）を，クォータニオンに直接変換する．有限でない要素がある場合は信頼度 c が負．直交性は検査しない．
template <typename T> Quaternion<T>  RotMatrixElements2Quaternion(T m11, T m12, T m13, T m21, T m22, T m23, T m31, T m32, T m33)
{
    Quaternion<T> qut;
    T me[9] = { m11, m12, m13, m21, m22, m23, m31, m32, m33 };
    for (int i=0; i<9; i++) {
        if (!std::isfinite((double)me[i])) {
            qut.init(-(T)1.0);
            return qut;
        }
    }
    T tr  = m11 + m22 + m33;
    T s, x, y, z;
    if (tr>=m11 && tr>=m22 && tr>=m33) {
        T r = (T)sqrt(Max((T)1.0 + tr, (T)0.0));
        s = (T)0.5*r;
        T f = r>(T)0.0 ? (T)0.5/r : (T)0.0;
        x = (m32 - m23)*f; y = (m13 - m31)*f; z = (m21 - m12)*f;
    }
    else if (m11>=m22 && m11>=m33) {
        T r = (T)sqrt(Max((T)1.0 + m11 - m22 - m33, (T)0.0));
        x = (T)0.5*r;
        T f = r>(T)0.0 ? (T)0.5/r : (T)0.0;
        s = (m32 - m23)*f; y = (m12 + m21)*f; z = (m13 + m31)*f;
    }
    else if (m22>=m33) {
        T r = (T)sqrt(Max((T)1.0 - m11 + m22 - m33, (T)0.0));
        y = (T)0.5*r;
        T f = r>(T)0.0 ? (T)0.5/r : (T)0.0;
        s = (m13 - m31)*f; x = (m12 + m21)*f; z = (m23 + m32)*f;
    }
    else {
        T r = (T)sqrt(Max((T)1.0 - m11 - m22 + m33, (T)0.0));
        z = (T)0.5*r;
        T f = r>(T)0.0 ? (T)0.5/r : (T)0.0;
        s = (m21 - m12)*f; x = (m13 + m31)*f; y = (m23 + m32)*f;
    }
    if (s<(T)0.0) { s = -s; x = -x; y = -y; z = -z;}
    qut.set(s, x, y, z);
    qut.normalize();

    return qut;
}


/// mtx は 3x3 以上の 2次元マトリックス．そうでない場合（空のマトリックスなど）は無効な単位クォータニオン (c=-1) を返す．
/// 直交性 (回転行列か) は検査しない．直交でない行列（せん断，スケールを含む行列）では，Shepperd の式による近似の回転を
/// 正規化して返す（AffineTrans::computeComponents() のせん断の近似と同じ用途．従来どおり）．純粋な回転行列であることを
/// 確かめる必要がある場合は，呼出し側で直交性と行列式 (+1) を検査すること．
template <typename T> Quaternion<T>  RotMatrix2Quaternion(Matrix<T> mtx)
{
    if (!_RotMatrixValid3x3(mtx)) {
        Quaternion<T> qut;
        qut.init(-(T)1.0);
        return qut;
    }
    return RotMatrixElements2Quaternion<T>(mtx.element(1, 1), mtx.element(1, 2), mtx.element(1, 3),
                                           mtx.element(2, 1), mtx.element(2, 2), mtx.element(2, 3),
                                           mtx.element(3, 1), mtx.element(3, 2), mtx.element(3, 3));
}



/////////////////////////////////////////////////////////////////////////////////////////////////////////////
// ベクトルの回転，クォータニオン
//

/**
ベクトル回転の高速計算

q のノルムが 1 の場合（丸め誤差の範囲）は従来と同じ式で計算する．1 でない場合は正規化した q で計算する
（以前は |q|^2 倍されていた）．ゼロ／非有限の q は単位回転．q.c<0（無効な回転）の場合も単位回転（座標を変えない）．@n
結果の n は計算し直す．c は v と q の小さい方（無効な回転では負になる），d は v の値（Quaternion::execRotation() と同じ）．

@sa http://www.euclideanspace.com/maths/algebra/realNormedAlgebra/quaternions/transforms/
*/
template <typename T> Vector<T>  VectorRotation(Vector<T> v, Quaternion<T> q)
{
    q = q._rotation_quaternion();       // 無効な回転 (c<0) は単位回転 (c は保持)

    Vector<T> vect;

    vect.x = (q.s*q.s + q.x*q.x - q.y*q.y -q.z*q.z)*v.x +
             ((T)2.0*q.x*q.y - (T)2.0*q.s*q.z)*v.y +
             ((T)2.0*q.x*q.z + (T)2.0*q.s*q.y)*v.z;

    vect.y = ((T)2.0*q.x*q.y + (T)2.0*q.s*q.z)*v.x +
             (q.s*q.s - q.x*q.x + q.y*q.y - q.z*q.z)*v.y +
             ((T)2.0*q.y*q.z - (T)2.0*q.s*q.x)*v.z;

    vect.z = ((T)2.0*q.x*q.z - (T)2.0*q.s*q.y)*v.x +
             ((T)2.0*q.y*q.z + (T)2.0*q.s*q.x)*v.y +
             (q.s*q.s - q.x*q.x - q.y*q.y + q.z*q.z)*v.z;

    vect.set(vect.x, vect.y, vect.z, 0.0, Min(v.c, (double)q.c), v.d);
    return vect;
}


/// VectorRotation() の逆回転．正規化，無効な回転，結果の n, c, d の扱いは VectorRotation() と同じ．
template <typename T> Vector<T>  VectorInvRotation(Vector<T> v, Quaternion<T> q)
{
    q = q._rotation_quaternion();

    Vector<T> vect;

    vect.x = (q.s*q.s + q.x*q.x - q.y*q.y -q.z*q.z)*v.x +
             ((T)2.0*q.x*q.y + (T)2.0*q.s*q.z)*v.y +
             ((T)2.0*q.x*q.z - (T)2.0*q.s*q.y)*v.z;

    vect.y = ((T)2.0*q.x*q.y - (T)2.0*q.s*q.z)*v.x +
             (q.s*q.s - q.x*q.x + q.y*q.y - q.z*q.z)*v.y +
             ((T)2.0*q.y*q.z + (T)2.0*q.s*q.x)*v.z;

    vect.z = ((T)2.0*q.x*q.z + (T)2.0*q.s*q.y)*v.x +
             ((T)2.0*q.y*q.z - (T)2.0*q.s*q.x)*v.y +
             (q.s*q.s - q.x*q.x - q.y*q.y + q.z*q.z)*v.z;

    vect.set(vect.x, vect.y, vect.z, 0.0, Min(v.c, (double)q.c), v.d);
    return vect;
}


/// 配列 v[0]〜v[2] を回転する（v を書き換えて返す）．正規化，無効な回転の扱いは VectorRotation(Vector<T>, Quaternion<T>) と同じ．
template <typename T> T*  VectorRotation(T* v, Quaternion<T> q)
{
    if (v==NULL || q.c<(T)0.0) return v;    // 無効な回転は単位回転（座標を変えない）
    q = q._rotation_quaternion();

    T x, y, z;

    x = (q.s*q.s + q.x*q.x - q.y*q.y -q.z*q.z)*v[0] +
        ((T)2.0*q.x*q.y - (T)2.0*q.s*q.z)*v[1] +
        ((T)2.0*q.x*q.z + (T)2.0*q.s*q.y)*v[2];

    y = ((T)2.0*q.x*q.y + (T)2.0*q.s*q.z)*v[0] +
        (q.s*q.s - q.x*q.x + q.y*q.y - q.z*q.z)*v[1] +
        ((T)2.0*q.y*q.z - (T)2.0*q.s*q.x)*v[2];

    z = ((T)2.0*q.x*q.z - (T)2.0*q.s*q.y)*v[0] +
        ((T)2.0*q.y*q.z + (T)2.0*q.s*q.x)*v[1] +
        (q.s*q.s - q.x*q.x - q.y*q.y + q.z*q.z)*v[2];

    v[0] = x;
    v[1] = y;
    v[2] = z;

    return v;
}


/// 配列 v[0]〜v[2] を逆回転する（v を書き換えて返す）．
template <typename T> T*  VectorInvRotation(T* v, Quaternion<T> q)
{
    if (v==NULL || q.c<(T)0.0) return v;
    q = q._rotation_quaternion();

    T x, y, z;

    x = (q.s*q.s + q.x*q.x - q.y*q.y -q.z*q.z)*v[0] +
        ((T)2.0*q.x*q.y + (T)2.0*q.s*q.z)*v[1] +
        ((T)2.0*q.x*q.z - (T)2.0*q.s*q.y)*v[2];

    y = ((T)2.0*q.x*q.y - (T)2.0*q.s*q.z)*v[0] +
        (q.s*q.s - q.x*q.x + q.y*q.y - q.z*q.z)*v[1] +
        ((T)2.0*q.y*q.z + (T)2.0*q.s*q.x)*v[2];

    z = ((T)2.0*q.x*q.z + (T)2.0*q.s*q.y)*v[0] +
        ((T)2.0*q.y*q.z - (T)2.0*q.s*q.x)*v[1] +
        (q.s*q.s - q.x*q.x - q.y*q.y + q.z*q.z)*v[2];

    v[0] = x;
    v[1] = y;
    v[2] = z;

    return v;
}


/**
ベクトル a を b の方向に回転させるクォータニオン．@n
a, b のどちらかが零ベクトルの場合は単位回転．@n
a と b が反平行に近い場合（cos(θ/2) が sqrt(ε) 未満）は 180度回転を返す．回転軸は a×b を使い，a×b から回転軸を決められない場合は
a に直交する軸（a の成分の絶対値が最小の座標軸と a の外積）を使う（反平行の回転軸は一意ではない）．
以前は反平行で無効 (c=-1，ゼロクォータニオン) を返し，θ が π と約 2.8e-4 ラジアン以内の場合は a×b の周りの 180度回転にしていた．
*/
template <typename T> Quaternion<T>  V2VQuaternion(Vector<T> a, Vector<T> b)
{
    Quaternion<T> qut((T)1.0, (T)0.0, (T)0.0, (T)0.0, (T)1.0);

    a.normalize();
    b.normalize();
    if (a.n<(T)Zero_Eps || b.n<(T)Zero_Eps) return qut;
    
    Vector<T> nr = a^b;
    nr.normalize();

    T cs2 = (a*b)/(T)2.0;            // θ/2 = 0〜π/2
    
    T sn;
    if (cs2>(T)0.5) sn = (T)0.0;
    else            sn = (T)sqrt(0.5 - cs2);

    T cs;
    if (cs2<-(T)0.5) cs = (T)0.0;
    else             cs = (T)sqrt(0.5 + cs2);

    // 反平行に近い場合 (cos(θ/2) が sqrt(ε) 未満，又は a×b から軸を決められない場合) は 180度回転にする．
    // 以前は sin(θ/2) が 1 と Zero_Eps 以内 (θ が π と約 2.8e-4 以内) で 180度回転にしていたので，その範囲では
    // 最大で約 2.8e-4 ラジアンの誤差があった．cos(θ/2) が sqrt(ε) 以上なら通常の式の誤差は sqrt(ε) 程度以下．
    if (cs<(T)std::sqrt(std::numeric_limits<T>::epsilon()) || (nr.n<Zero_Eps && cs2<(T)0.0)) {
        if (nr.n<Zero_Eps) {        // a×b から軸を決められない: a に直交する軸を選ぶ（一意ではない）
            T ax = Xabs(a.x), ay = Xabs(a.y), az = Xabs(a.z);
            Vector<T> e((T)0.0, (T)0.0, (T)0.0);
            if (ax<=ay && ax<=az) e.x = (T)1.0;
            else if (ay<=az)      e.y = (T)1.0;
            else                  e.z = (T)1.0;
            nr = a^e;
            nr.normalize();
        }
        qut.setRotation((T)PI, nr);
        return qut;
    }

    //
    if (cs>(T)1.0) qut.set((T)1.0, (T)0.0, (T)0.0, (T)0.0, (T)1.0, -(T)1.0);
    else           qut.set(cs, nr.x*sn, nr.y*sn, nr.z*sn, (T)1.0, (T)Min(a.c, b.c));
    
    return qut;
}


/// 3点 a, b, c から，ベクトル a→b を b→c の向きに回転するクォータニオンを求める．信頼度が負の点がある場合は，回転しないクォータニオン．
template <typename T> Quaternion<T>  PPPQuaternion(Vector<T> a, Vector<T> b, Vector<T> c)
{
    Quaternion<T> qut((T)1.0, (T)0.0, (T)0.0, (T)0.0, (T)1.0);

    if (a.c<(T)0.0 || b.c<(T)0.0 || c.c<(T)0.0) return qut;

    qut = V2VQuaternion<T>(b-a, c-b);
    return qut;
}


/// ベクトル a を，点 b から点 c への向きに回転するクォータニオンを求める．信頼度が負の引数がある場合は，回転しないクォータニオン．
template <typename T> Quaternion<T>  VPPQuaternion(Vector<T> a, Vector<T> b, Vector<T> c)
{
    Quaternion<T> qut((T)1.0, (T)0.0, (T)0.0, (T)0.0, (T)1.0);

    if (a.c<(T)0.0 || b.c<(T)0.0 || c.c<(T)0.0) return qut;

    qut = V2VQuaternion<T>(a, c-b);
    return qut;
}


/// 点 a から点 b へのベクトルを，ベクトル c の向きに回転するクォータニオンを求める．信頼度が負の引数がある場合は，回転しないクォータニオン．
template <typename T> Quaternion<T>  PPVQuaternion(Vector<T> a, Vector<T> b, Vector<T> c)
{
    Quaternion<T> qut((T)1.0, (T)0.0, (T)0.0, (T)0.0, (T)1.0);

    if (a.c<(T)0.0 || b.c<(T)0.0 || c.c<(T)0.0) return qut;

    qut = V2VQuaternion<T>(b-a, c);
    return qut;
}


/**
Quaternion<T>  SlerpQuaternion(Quaternion<T> qa, Quaternion<T> qb, T t)

クォータニオンの球面線形補間 (Spherical Linear Interpolation)．

始点から終点までの最短の回転を補間する．
内積が負の場合は，同じ回転を表す -qb を終点に用いる．
両者がほぼ同じ場合は，線形補間の結果を正規化する．

ノルムが 1 でない入力は正規化して使う（ゼロ／非有限は単位回転）．
どちらかが無効な回転 (c<0) の場合は，無効 (c=-1) の単位クォータニオンを返す．

@param   qa  始点のクオータニオン
@param   qb  終点のクオータニオン
@param   t   パラメータ 0〜1

@return  補間結果のクオータニオン

@par SLERP
q(t) = qa*sin((1-t)*th)/sin(th) + qb*sin(t*th)/sin(th)
*/
template <typename T> Quaternion<T>  SlerpQuaternion(Quaternion<T> qa, Quaternion<T> qb, T t)
{
    if (qa.c<(T)0.0 || qb.c<(T)0.0) {
        Quaternion<T> qi;
        qi.init(-(T)1.0);
        return qi;
    }
    // n が 1 でない場合（従来の条件）と，実際のノルムが 1 でない場合（n のキャッシュが誤っている場合）に正規化する
    if (qa.n!=(T)1.0 || !qa._is_unit_norm()) qa.normalize();
    if (qb.n!=(T)1.0 || !qb._is_unit_norm()) qb.normalize();

    T dot = qa.x*qb.x + qa.y*qb.y + qa.z*qb.z + qa.s*qb.s;
    if (dot<(T)0.0) {
        qb = -qb;
        dot = -dot;
    }
    if (dot>(T)1.0) dot = (T)1.0;

    Quaternion<T> qc;
    const T th = (T)acos(dot);
    const T sn = (T)sin(th);
    if (sn<=(T)Sin_Tolerance) {
        qc = qa*((T)1.0-t) + qb*t;
    }
    else {
        qc = qa*((T)sin(((T)1.0-t)*th)/sn) + qb*((T)sin(t*th)/sn);
    }
    qc.normalize();

    return qc;
}


}        // namespace


#endif 

