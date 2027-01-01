#ifndef  __JBXL_CPP_MATRIX_H_
#define  __JBXL_CPP_MATRIX_H_

/**
@brief    任意次元の行列 (多次元配列) のテンプレートクラス Matrix と，行列・ベクトルの演算，4x4 行列の積と逆行列
@file     Matrix++.h
@author   Fumi.Iseki (C)

添字は 1 から始まる．
*/


#include "tools++.h"
#include <math.h>
#include <cmath>
#include <limits.h>
#include <stdarg.h>
#include <stdint.h>
#include <limits>
#include "Vector.h"


//
namespace jbxl {


/**
<code>template &lt;typename T=double&gt; class  Matrix</code>

@par 多次元マトリックス型  Matrix 
<ul>
<li>注: Matrix型の引数は (行, 列, ....)となるので，直接メモリにアクセスする場合は注意が必要である．</li>
<li>2次元(3x3)の場合...., (1,1), (1,2), (1,3), (2,1), (2,2), (2,3), (3,1), ....</li>
<li>3次元(2x2x2)の場合... (1,1,1), (1,1,2), (1,2,1), (1,2,2), (2,1,1), ....</li>
</ul>

@par メモリの所有権
<ul>
<li>代入とコピーは浅いコピーで，バッファ (sz, mx) を共有する．デストラクタは解放しないので，free() を手動で呼ぶ．
  共有しているどちらか一方だけを，最後に一度だけ free() すること．</li>
<li>現在のバッファを解放する操作（free()，init(nn, ...)，getm()，成功した alloc()，成功した replace()）は，バッファの単独の所有者だけが
  行うこと．浅いコピーの一方でこれらを呼ぶと，もう一方は解放済みのバッファを指す．
  <ul>
  <li>free()：sz, mx を解放して空にする．</li>
  <li>init(nn, ...)：先に現在のバッファを解放してから確保する（従来どおり）．大きさが不正，又は確保できない場合は空になる．</li>
  <li>getm(nn, size)：確保に成功すると現在のバッファを解放して入れ替える．失敗した場合も現在のバッファを解放して空になる．size が NULL なら何もしない．</li>
  <li>alloc(nn, size)：確保に成功した場合だけ現在のバッファを解放して入れ替える．失敗した場合は何も変更しない (false)．</li>
  <li>replace(a)：a の独立した複製を作り，成功した場合だけ現在のバッファを解放して入れ替える．失敗した場合は何も変更しない (false)．</li>
  </ul>
</li>
<li>現在のバッファを解放しない操作
  <ul>
  <li>init()（引数なし）：参照を切り離して空にする（解放しない）．共有している場合に，自分の側だけを空にするのに使う．</li>
  <li>dup(a)：a の独立した複製を持つ．現在のバッファは解放しない（*this = 他 の直後に呼ぶ使い方のため．自分が単独で所有していた
    バッファはリークする）．単独で所有しているバッファを置き換える場合は replace(a) を使う．複製を確保できない場合は空になる．</li>
  </ul>
</li>
<li>n, r, sz は public だが，直接書き換えて不整合にしないこと．element() は添字の範囲と r を越えないことを検査するが，
  sz, mx が不正なポインタ（解放済み，大きさの違う領域）であることは検出できない．</li>
</ul>

@par 要素の型
T は実数（浮動小数点型）を想定する．バッファを malloc/free で扱うので，C++ の非自明な型（コンストラクタ等を持つ型）は使えない．
整数型でも使えるが，積和や除算は T で計算する（オーバーフローや切り捨てに注意）．
*/
template <typename T=double> class  Matrix
{
public:
    int  n;             ///< 次元数
    int  r;             ///< 全要素数 sz[0]*sz[1]*...*sz[n-1]
    int  d;             ///< 汎用
    int* sz;            ///< 各次元の要素数 sz[0] 〜 sz[n-1]
    T*   mx;            ///< 要素 mx[0] 〜 mx[r-1]
    T    err;           ///< エラー時にこれを参照用として返す．

public:
    Matrix()  { init();}
    Matrix(int nn, ...);
    virtual ~Matrix() {}    ///< 関数にコピー渡しした場合に，関数内でディストラクトされても良い様に free() は使用しない．

    /// 参照を切り離して空にする．バッファは解放しない（解放は free()）．
    void  init() { n = r = d = 0; err = (T)0; sz = NULL; mx = NULL;}
    void  init(int nn, ...);
    
    void  getm(int nn, int* size);
    bool  alloc(int nn, const int* size);
    T&    element(int i, ...);
    void  clear(T v=T(0)) { if (mx!=NULL) for(int i=0;i<r;i++) mx[i]=v;}
    /// a の独立した複製を持つ．現在のバッファは解放しない（*this = 他 の直後に呼ぶ使い方のため）．確保できない場合は空になる．
    void  dup(Matrix<T> a) { *this = dup_Matrix(a);}    
    bool  replace(Matrix<T> a);

    /// free() は手動で呼び出す．バッファの単独の所有者だけが呼ぶこと．
    void  free() { if(sz!=NULL) ::free(sz); if(mx!=NULL) ::free(mx); init();}   
};


/**
<code>template &lt;typename T&gt;  Matrix&lt;T&gt;::Matrix(int nn, ...)</code>

コンストラクタ 

@param  nn   マトリックスの次元数．
@param  ...  各次元の要素数．

@par 例
@code
    Matrix(1, 4)      --- 4元ベクトル
    Matrix(2, 3, 4)   --- 3x4 の2次元マトリックス
    Matrix(3, 2, 4, 3) -- 2x4x3 の3次元マトリックス
@endcode
*/
template <typename T>  Matrix<T>::Matrix(int nn, ...) 
{
    init();
    if (nn<=0 || (size_t)nn>SIZE_MAX/sizeof(int)) return;

    int* size = (int*)malloc(nn*sizeof(int));
    if (size==NULL) return;

    va_list argsptr;
    va_start(argsptr, nn);
    for (int i=0; i<nn; i++) size[i] = (int)va_arg(argsptr, int);
    va_end(argsptr);

    alloc(nn, size);
    ::free(size);
    return;
}


/**
<code>template &lt;typename T&gt;  void  Matrix&lt;T&gt;::init(int nn, ...)</code>

現在のバッファ部を解放して (free())，任意(n)次元の実数マトリックスのバッファ部をつくり出す．@n
要素自体は (T)0に初期化される．現在のバッファ部を解放する以外は，コンストラクタと同じ．@n
大きさが不正な場合やメモリを確保できない場合は，空 (sz, mx が NULL, r が 0) になる．@n
現在のバッファを解放するので，バッファの単独の所有者だけが呼ぶこと（浅いコピーと共有している場合は，先に init() で切り離す）．

@param  nn   マトリックスの次元数．
@param  ...  各次元の要素数．
*/
template <typename T>  void  Matrix<T>::init(int nn, ...) 
{
    free();
    if (nn<=0 || (size_t)nn>SIZE_MAX/sizeof(int)) return;

    int* size = (int*)malloc(nn*sizeof(int));
    if (size==NULL) return;

    va_list argsptr;
    va_start(argsptr, nn);
    for (int i=0; i<nn; i++) size[i] = (int)va_arg(argsptr, int);
    va_end(argsptr);

    alloc(nn, size);
    ::free(size);
    return;
}


/**
<code>template &lt;typename T&gt;  void  Matrix&lt;T&gt;::getm(int nn, int* size)</code>
  
現在のバッファ部を解放して，任意(n)次元の実数マトリックスのバッファ部をつくり出す．@n
要素自体は (T)0に初期化される．init(nn, ...) とは引数の形が違うだけ．@n
size が NULL の場合は何もしない．大きさが不正な場合やメモリを確保できない場合は，現在のバッファ部を解放して空になる．
バッファの単独の所有者だけが呼ぶこと．

@param  nn    マトリックスの次元数．
@param  size  size[0]〜size[nn-1]: 各次元の要素数．
*/
template <typename T>  void  Matrix<T>::getm(int nn, int* size)
{
    if (size==NULL) return;
    if (!alloc(nn, size)) free();
    return;
}


/**
<code>template &lt;typename T&gt;  bool  Matrix&lt;T&gt;::alloc(int nn, const int* size)</code>

nn次元，各次元の要素数 size[] のバッファ部を新しく確保し，成功した場合だけ現在のバッファ部を解放して入れ替える．@n
次元数，各次元の要素数は 1以上で，全要素数が int に収まらなければならない．@n
size は現在の sz を指していても良い．

@retval true   成功．
@retval false  失敗．現在のバッファ部は変更しない．
*/
template <typename T>  bool  Matrix<T>::alloc(int nn, const int* size)
{
    if (nn<=0 || size==NULL || (size_t)nn>SIZE_MAX/sizeof(int)) return false;

    int num = 1;
    for (int i=0; i<nn; i++) {
        if (size[i]<=0 || num>INT_MAX/size[i]) return false;
        num *= size[i];
    }
    if ((size_t)num>SIZE_MAX/sizeof(T)) return false;

    int* nsz = (int*)malloc((size_t)nn*sizeof(int));
    T*   nmx = (T*)malloc((size_t)num*sizeof(T));
    if (nsz==NULL || nmx==NULL) {
        if (nsz!=NULL) ::free(nsz);
        if (nmx!=NULL) ::free(nmx);
        return false;
    }
    for (int i=0; i<nn;  i++) nsz[i] = size[i];
    for (int i=0; i<num; i++) nmx[i] = (T)0;

    free();
    n  = nn;
    r  = num;
    sz = nsz;
    mx = nmx;
    return true;
}


/**  
<code>template &lt;typename T&gt;  T&amp;  Matrix&lt;T&gt;::element(int i, ...)</code>

Matrix の要素を返す．次元数に制限はない．インデックスは1から数える（0からではない）．@n
データが無い場合や，どれかのインデックスが 1〜その次元の要素数 の範囲外の場合は err を返す．@n
public な n, sz, r が不整合な場合（各次元の要素数が正でない，線形の添字が int に収まらない，r 以上になる）も err を返す
（オーバーフローと r を越える参照を防ぐ）．sz, mx が不正なポインタであることは検出できない．

@par 参考
1次元配列へのアクセスインデックス
@code
    1次元: element(i)                                                                    (i-1)
    2次元: element(i,j)                                        (j-1) +             sz[1]*(i-1)
    3次元: element(i,j,k)                  (k-1) +       sz[2]*(j-1) +       sz[1]*sz[2]*(i-1)
    4次元: element(i,j,k,l)  (l-1) + sz[3]*(k-1) + sz[2]*sz[3]*(j-1) + sz[1]*sz[2]*sz[3]*(i-1)
    ...................
@endcode
*/
template <typename T>  T&  Matrix<T>::element(int i, ...) 
{
    if (n<=0 || r<=0 || sz==NULL || mx==NULL) return err;

    va_list argsptr;
    va_start(argsptr, i);
    long long dx = 0;
    for (int m=0; m<n; m++) {
        int idx = i;
        if (m>0) idx = (int)va_arg(argsptr, int);
        if (idx<1 || idx>sz[m]) {
            va_end(argsptr);
            return err;
        }
        dx = dx*(long long)sz[m] + idx - 1;     // dx < r <= INT_MAX，sz[m] <= INT_MAX なので long long でオーバーフローしない
        if (dx>=(long long)r) {                 // 不整合な sz と r（r を越える参照）
            va_end(argsptr);
            return err;
        }
    }
    va_end(argsptr);

    return mx[dx];
}


/**
<code>template &lt;typename T&gt; void   print_Matrix(FILE* fp, Matrix&lt;T&gt; a)</code>

実数マトリックスの要素を標準出力に書き出す．デバッグ用．

@param  fp  出力先のファイルディスクリプタ
@param  a   プリントするマトリックス
*/
template <typename T> void   print_Matrix(FILE* fp, Matrix<T> a)
{
    if (fp==NULL || a.n<=0 || a.sz==NULL || a.mx==NULL || a.sz[a.n-1]<=0) return;

    for (int i=0; i<a.r; i++) {
        fprintf(fp, "  %15lf", (double)a.mx[i]);
        if ((i+1)%a.sz[a.n-1]==0) fprintf(fp, "\n");
    }
}


/**
<code>template &lt;typename T&gt;  bool  Matrix&lt;T&gt;::replace(Matrix&lt;T&gt; a)</code>

自分が所有しているバッファを，a の独立した複製で置き換える．@n
先に複製を作り，成功した場合だけ現在のバッファを解放するので，a が自分自身でも良い．
現在のバッファを他と共有している場合は使わないこと（共有している側が解放済みのバッファを指すことになる）．

@retval true   成功．a が空の場合は空になる．
@retval false  メモリを確保できない．現在のバッファは変更しない．
*/
template <typename T>  bool  Matrix<T>::replace(Matrix<T> a)
{
    Matrix<T> mtx;
    if (a.sz!=NULL && a.mx!=NULL && a.n>0) {
        if (!mtx.alloc(a.n, a.sz) || mtx.r!=a.r) {
            mtx.free();
            return false;
        }
        for (int i=0; i<a.r; i++) mtx.mx[i] = a.mx[i];
    }
    mtx.d   = a.d;
    mtx.err = a.err;

    free();
    *this = mtx;
    return true;
}


/**
<code>template &lt;typename T&gt;  Matrix&lt;T&gt;  dup_Matrix(Matrix&lt;T&gt; a)</code>

同じ Matrixデータを作り出す．ただしメモリ部は共有しない．@n
メモリを確保できない場合は空のマトリックスを返す．@n
err (element() の範囲外参照で返す値) は従来から 1 に設定される（参照しているコードは無い．互換性のため変更しない）．
*/
template <typename T>  Matrix<T>  dup_Matrix(Matrix<T> a)
{
    Matrix<T> mtx;
    
    if (a.sz!=NULL) {
        mtx.getm(a.n, a.sz);
        if (a.mx!=NULL && mtx.r==a.r) {
            for (int i=0; i<a.r; i++) {
                mtx.mx[i] = a.mx[i];
            }
        }
    }
    
    mtx.d   = a.d;
    mtx.err = (T)(1);
    //
    return mtx;
}



////////////////////////////////////////////////////////////////////////////////////////////////
// オペレータ

/// 次元数 nn，各次元の要素数 size[] が正で，その積が r と一致するか（Matrix の内部の整合性）．
template <typename T>  bool  _MatrixValidShape(const Matrix<T>& a)
{
    if (a.n<=0 || a.sz==NULL || a.mx==NULL || a.r<=0) return false;
    long long num = 1;
    for (int i=0; i<a.n; i++) {
        if (a.sz[i]<=0) return false;
        num *= a.sz[i];
        if (num>(long long)a.r) return false;
    }
    return num==(long long)a.r;
}


/**
<code>template &lt;typename T&gt;  Matrix&lt;T&gt; operator * (const Matrix&lt;T&gt; a, const Matrix&lt;T&gt; b)</code>

マトリックスの掛け算．@n
マトリックス a, bを掛け算して，結果のマトリックスを返す．

@param  a  掛けられるマトリックス．
@param  b  掛けるマトリックス．

@return 掛け算結果のマトリックス．掛け算不能，または失敗の場合は空のマトリックス．
*/
template <typename T>  Matrix<T> operator * (const Matrix<T> a, const Matrix<T> b)
{
    int  i, j, k, n, ii, aa, bb;
    int  *sz, *sa, *sb, *sc, *cx;
    T    st;
    Matrix<T> c;

    if (a.mx==NULL || b.mx==NULL || a.sz==NULL || b.sz==NULL) return c;
    if (a.n<=0 || b.n<=0)         return c;
    if (!_MatrixValidShape(a) || !_MatrixValidShape(b)) return c;   // sz と r が不整合な場合は，範囲外の参照になる
    if (a.sz[a.n-1]!=b.sz[0])     return c;
    if ((long long)a.n + (long long)b.n - 2 > (long long)INT_MAX) return c;

    // 結果の各次元の要素数の積 (= 全要素数，stride) が int に収まるかを，乗算の前に検査する．
    // 入力の stride (sa, sb) は入力の全要素数以下なので，入力が整合していればオーバーフローしない．
    {
        long long num = 1;
        for (i=0; i<a.n-1; i++) { num *= a.sz[i]; if (num>(long long)INT_MAX) return c;}
        for (i=1; i<b.n;   i++) { num *= b.sz[i]; if (num>(long long)INT_MAX) return c;}
        if ((size_t)num>SIZE_MAX/sizeof(T)) return c;
    }

    n  = a.n + b.n - 2;
    if (n==0) {                     // 1次元同士（内積）は要素数 1 のマトリックスにする
        c.init(1, 1);
        if (c.mx!=NULL) {
            st = (T)0;
            for (k=0; k<b.sz[0]; k++) st = st + a.mx[k]*b.mx[k];
            c.mx[0] = st;
        }
        return c;
    }
    sz = (int*)malloc((size_t)n*sizeof(int));
    if (sz==NULL) return c;
    sa = (int*)malloc((size_t)a.n*sizeof(int));
    if (sa==NULL) {free(sz); return c;}
    sb = (int*)malloc((size_t)b.n*sizeof(int));
    if (sb==NULL) {free(sz); free(sa); return c;}
    sc = (int*)malloc((size_t)n*sizeof(int));
    if (sc==NULL) {free(sz); free(sa); free(sb); return c;}
    cx = (int*)malloc((size_t)n*sizeof(int));
    if (cx==NULL) {free(sz); free(sa); free(sb); free(sc); return c;}

    for (i=0; i<a.n-1; i++) sz[i] = a.sz[i];
    for (i=1; i<b.n; i++)   sz[a.n-2+i] = b.sz[i];

    sa[a.n-1] = sb[b.n-1] = sc[n-1] = 1;
    for (i=a.n-2; i>=0; i--) sa[i] = sa[i+1]*a.sz[i+1];
    for (i=b.n-2; i>=0; i--) sb[i] = sb[i+1]*b.sz[i+1];
    for (i=n-2;   i>=0; i--) sc[i] = sc[i+1]*sz[i+1];

    c.getm(n, sz);

    if (c.sz!=NULL) {
       for (i=0; i<c.r; i++) {
            ii = i;
            for (j=0; j<c.n; j++) {
                cx[j] = ii / sc[j]; 
                ii = ii % sc[j];
            }
            aa = bb = 0;
            for (j=0; j<a.n-1; j++) aa = aa + sa[j]*cx[j]; 
            for (j=1; j<b.n;   j++) bb = bb + sb[j]*cx[j+a.n-2];

            st = (T)0;
            for (k=0; k<b.sz[0]; k++) st = st + a.mx[k+aa]*b.mx[bb+sb[0]*k];
            c.mx[i] = st;
        }
    }
        
    free(sz);
    free(sa);
    free(sb);
    free(sc);
    free(cx);

    return c;
}


/**
<code>template &lt;typename T&gt;  Vector&lt;T&gt; operator * (const Matrix&lt;T&gt; a, const Vector&lt;T&gt; v)</code>

マトリックスとベクトルの掛け算．@n
マトリックス a と 3Dベクトル vを掛け算して，結果のベクトルを返す．@n
v は 3要素の 1次元マトリックスとして a に掛ける（a の最後の次元の要素数が 3 でなければならない）．
結果の要素数が 3以上の場合は，先頭の 3要素を返す（4x3 や多次元の結果では残りの要素は捨てる．従来どおり）．@n
結果のノルム n は計算し直す．信頼度 c と汎用 d は v の値を引き継ぐ．

@param  a  掛けられるマトリックス．
@param  v  掛けるベクトル．

@return 掛け算結果のベクトル．掛け算不能，または失敗の場合は 0ベクトル（n=0，c と d は v の値）．
*/
template <typename T>  Vector<T> operator * (const Matrix<T> a, const Vector<T> v)
{
    Vector<T> vct((T)0, (T)0, (T)0, 0.0, v.c, v.d);

    Matrix<T> b(1, 3);
    if (b.mx==NULL) return vct;
    b.mx[0] = v.x;
    b.mx[1] = v.y;
    b.mx[2] = v.z;

    Matrix<T> c = a*b;
    b.free();

    if (c.mx==NULL || c.r<3) {      // 結果が 3要素以上の場合だけ使う
        c.free();
        return vct;
    }
    vct.set(c.mx[0], c.mx[1], c.mx[2], 0.0, v.c, v.d);     // n を計算し直す
    c.free();

    return vct;
}


template <typename T> inline Matrix<T> operator - (const Matrix<T> a)
{   
    Matrix<T>  c;
    c.getm(a.n, a.sz);
    if (c.mx!=NULL && a.mx!=NULL) for (int i=0; i<c.r; i++) c.mx[i] = -a.mx[i];
    return c;
}


template <typename T> inline Matrix<T> operator + (const Matrix<T> a, const Matrix<T> b)
{ 
    Matrix<T>  c;
    if (!isSameDimension(a, b)) return c;
    
    if (a.mx==NULL || b.mx==NULL) return c;
    c.getm(a.n, a.sz);
    if (c.mx!=NULL) for (int i=0; i<c.r; i++) c.mx[i] = a.mx[i] + b.mx[i];
    return c;
}


template <typename T> inline Matrix<T> operator - (const Matrix<T> a, const Matrix<T> b)
{ 
    Matrix<T>  c;
    if (!isSameDimension(a, b)) return c;

    if (a.mx==NULL || b.mx==NULL) return c;
    c.getm(a.n, a.sz);
    if (c.mx!=NULL) for (int i=0; i<c.r; i++) c.mx[i] = a.mx[i] - b.mx[i];
    return c;
}


//
template <typename T, typename R> inline Matrix<T> operator * (const R d, const Matrix<T> a)
{ 
    Matrix<T>  c;
    c.getm(a.n, a.sz);
    if (c.mx!=NULL && a.mx!=NULL) for (int i=0; i<c.r; i++) c.mx[i] = (T)(d)*a.mx[i];
    return c;
}


//
template <typename T, typename R> inline Matrix<T> operator * (const Matrix<T> a, const R d)
{ 
    Matrix<T>  c;
    c.getm(a.n, a.sz);
    if (c.mx!=NULL && a.mx!=NULL) for (int i=0; i<c.r; i++) c.mx[i] = a.mx[i]*(T)d;
    return c;
}


//
template <typename T, typename R> inline Matrix<T> operator / (const Matrix<T> a, const R d)
{
    Matrix<T>  c;
    c.getm(a.n, a.sz);
    if (c.mx!=NULL && a.mx!=NULL) for (int i=0; i<c.r; i++) c.mx[i] = a.mx[i]/(T)d;
    return c;
}


template <typename T> inline bool operator == (const Matrix<T> v1, const Matrix<T> v2)
{
    if (!isSameDimension(v1, v2)) return false;
    if (v1.mx==NULL || v2.mx==NULL) return v1.mx==v2.mx;
    for (int i=0; i<v1.r; i++) if (v1.mx[i]!=v2.mx[i]) return false;
    return true;
}


template <typename T> inline bool isSameDimension(const Matrix<T> v1, const Matrix<T> v2)
{
    if (v1.n!=v2.n || v1.r!=v2.r) return false;
    if (v1.sz==NULL || v2.sz==NULL) return v1.sz==v2.sz;
    for (int i=0; i<v1.n; i++) if (v1.sz[i]!=v2.sz[i]) return false;
    return true;
}



////////////////////////////////////////////////////////////////////////////////////////////////
// 4x4 行列（T m[4][4]）の補助関数．ヒープを使わない．AffineTrans の行列演算で使う．
// MeshLib の GLTFDataTool.cpp の _mul_matrix4()，_finite_matrix4()，_inv_matrix4() と同じ計算．
// Matrix4Inverse() は浮動小数点型だけを対象とする（整数型はコンパイルエラー）．

/// 全ての要素が有限か
template <typename T> inline bool  Matrix4Finite(const T m[4][4])
{
    for (int i=0; i<4; i++) for (int j=0; j<4; j++) if (!std::isfinite((double)m[i][j])) return false;
    return true;
}


/// c = a*b．c は a や b と同じでも良い．
template <typename T> inline void  Matrix4Multiply(const T a[4][4], const T b[4][4], T c[4][4])
{
    T t[4][4];
    for (int i=0; i<4; i++) {
        for (int j=0; j<4; j++) {
            T sum = (T)0;
            for (int k=0; k<4; k++) sum += a[i][k]*b[k][j];
            t[i][j] = sum;
        }
    }
    for (int i=0; i<4; i++) for (int j=0; j<4; j++) c[i][j] = t[i][j];
}


/**
<code>template &lt;typename T&gt; bool  Matrix4Inverse(const T m[4][4], T inv[4][4])</code>

4x4 行列の逆行列を，部分ピボット選択付きの Gauss-Jordan 法で計算する．inv は m と同じでも良い．@n
特異な場合 (ピボットの絶対値が JBXL_EPS 未満)，入力，演算の途中，結果のいずれかに有限でない値がある場合は false (inv は変更しない)．
ピボットの判定は絶対値なので，要素が全体に非常に小さい (JBXL_EPS 程度の) 行列は，数学的に正則でも特異と判定される
（GLTFDataTool の _inv_matrix4() と同じ閾値．仕様は変更していない）．@n
T は浮動小数点型に限る．整数型では JBXL_EPS が 0 になってゼロのピボットを通過し (0 除算)，逆行列も一般に整数にならないので，
static_assert でコンパイルエラーにする．
*/
template <typename T> bool  Matrix4Inverse(const T m[4][4], T inv[4][4])
{
    static_assert(!std::numeric_limits<T>::is_integer, "Matrix4Inverse() needs a floating point type");
    if (!Matrix4Finite(m)) return false;
    T a[4][8];
    for (int i=0; i<4; i++) {
        for (int j=0; j<4; j++) {
            a[i][j]   = m[i][j];
            a[i][j+4] = (i==j) ? (T)1 : (T)0;
        }
    }
    for (int c=0; c<4; c++) {
        int p = c;
        for (int r=c+1; r<4; r++) if (std::fabs(a[r][c])>std::fabs(a[p][c])) p = r;
        if (!(std::fabs(a[p][c])>=(T)JBXL_EPS)) return false;          // NaN の比較は false
        if (p!=c) for (int j=0; j<8; j++) { T t = a[c][j]; a[c][j] = a[p][j]; a[p][j] = t;}
        T pv = a[c][c];
        for (int j=0; j<8; j++) {
            a[c][j] /= pv;
            if (!std::isfinite((double)a[c][j])) return false;
        }
        for (int r=0; r<4; r++) {
            if (r==c) continue;
            T f = a[r][c];
            if (f!=(T)0) {
                for (int j=0; j<8; j++) {
                    a[r][j] -= f*a[c][j];
                    if (!std::isfinite((double)a[r][j])) return false;
                }
            }
        }
    }
    for (int i=0; i<4; i++) for (int j=0; j<4; j++) inv[i][j] = a[i][j+4];
    return true;
}


}       // namespace

#endif 
