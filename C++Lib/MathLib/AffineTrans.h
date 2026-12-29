#ifndef  __JBXL_CPP_AFFINETRANS_H_
#define  __JBXL_CPP_AFFINETRANS_H_

/**
@brief    Affine変換 ライブラリ ヘッダ
@file     AffineTrans.h
@author   Fumi.Iseki (C)
*/

#include  "Rotation.h"


//
namespace  jbxl {


/////////////////////////////////////////////////////////////////////////////////////////////////////////////
// Affine Transfer
//

/**
アフィン変換
    拡大縮小，回転，平行移動（のみ）

変換の合成：A*B => Bの変換 -> Aの変換

行列（Matrix）のメモリの所有権について
    - コンストラクタは 4x4 の単位行列を確保する．デストラクタは解放しない．不要になったら free() を呼ぶ．
    - 代入とコピーは浅いコピーで，行列のメモリを共有する．共有しているどちらか一方だけを free() すること．
    - init() は既存の行列を解放せずに確保し直す（共有している場合のため）．自分の行列を所有している
      ことが明らかな場合に単位変換へ戻すには reset() を使う．
    - dup(a) は既存の行列を解放せずに a の複製を持つ（*this = p の後に呼ぶ使い方があるため）．
      自分の行列を所有している場合は，先に free() するか，newAffineTrans()，dup(void)，replaceAffineTrans() を使う．
    - operator *，getInverseAffine()，dup(void) が返す AffineTrans の行列は，受け取った側が所有する．
*/
template <typename T=double> class  DllExport AffineTrans
{
private:
    Matrix<T>        matrix;        // Matrix(2, 4, 4); 2次元 4x4行列 

    Vector<T>        shift;
    Vector<T>        scale;
    Quaternion<T>    rotate;

private:
    bool             _changed_matrix;
    bool             _changed_components;
    bool             _matrix_no_scale;      // matrix は computeMatrix(false) で作られた (スケールを含まない)

public:
    AffineTrans(void) { init();}
    virtual ~AffineTrans(void) {}

    /// 単位変換にする (初回の状態設定)．既に持っている行列は解放しない (getMatrix() などで共有されている場合がある)．
    void   init(void) { initComponents(); matrix = Matrix<T>(2, 4, 4); _changed_matrix = false; computeMatrix();}
    void   setup(void){ init();}
    /// 自分が所有している行列を解放してから単位変換にする．行列を他と共有している場合は使わないこと．
    /// free() の後や，コンストラクタの直後でも使える（free() は行列が無ければ何もしない）．
    void   reset(void){ free(); init();}
    void   initComponents(void) { initScale(); initRotation(); initShift();}

    void   set(Vector<T> s, Quaternion<T> q, Vector<T> t) { scale = s; shift = t, rotate = q; computeMatrix();}
    void   free(void) { initComponents(); matrix.free(); _changed_matrix = false; _changed_components = false; _matrix_no_scale = false;}
    void   clear(void){ initComponents(); matrix.clear(); _changed_matrix = false; computeMatrix();}
    void   dup(AffineTrans a);
    AffineTrans<T>  dup(void);

    void   clean_matrix(void)           { _changed_matrix = false;}
    void   clean_components(void)       { _changed_components = false;}
    void   changed_matrix(void)         { _changed_matrix = true;}
    void   changed_components(void)     { _changed_components = true;}
    bool   is_changed_matrix(void)      { return _changed_matrix;}        // true なら computeComponents() を実行する（推奨）
    bool   is_changed_components(void)  { return _changed_components;}    // true なら computeMatrix() を実行する（推奨）
    bool   need_compute_matrix(void)    { return ( _changed_components && !_changed_matrix);}
    bool   need_compute_components(void){ return (!_changed_components &&  _changed_matrix);}

    void   computeMatrix(bool with_scale = true);
    void   computeComponents(void);

    void   initShift(void) { shift.init(); _changed_components = true;}
    void   initScale(void) { scale.set((T)1.0, (T)1.0, (T)1.0); _changed_components = true;}
    void   initRotation(void) { rotate.init(); _changed_components = true;}

    void   setShift(T x, T y, T z) { shift.set(x, y, z); _changed_components = true;}
    void   setScale(T x, T y, T z) { scale.set(x, y, z); _changed_components = true;}
    void   setRotation(T s, T x, T y, T z) { rotate.set(s, x, y, z); _changed_components = true;}

    void   setShift(Vector<T> v) { shift = v; _changed_components = true;}
    void   setScale(Vector<T> v) { scale = v; _changed_components = true;}
    void   setRotation(Quaternion<T> q) { rotate = q; _changed_components = true;}

    void   addShift(T x, T y, T z) { shift.x += x; shift.y += y; shift.z += z; _changed_components = true;}
    void   addScale(T x, T y, T z) { scale.x *= x; scale.y *= y; scale.z *= z; _changed_components = true;}
    void   addRotation(T s, T x, T y, T z) { Quaternion<T> q(s, x, y, z); rotate = q*rotate; _changed_components = true;}

    void   addShift(Vector<T> v) { shift = shift + v; _changed_components = true;}
    void   addScale(Vector<T> v) { addScale(v.x, v.y, v.z);}
    void   addRotation(Quaternion<T> q) { rotate = q*rotate; _changed_components = true;}

    void   setMatrix(int i, int j, T v) { matrix.element(i, j) = v; _changed_matrix = true; _matrix_no_scale = false;}
    T      getMatrix(int i, int j) { return matrix.element(i, j);}
    void   element(int i, int j, T v) { matrix.element(i, j) = v; _changed_matrix = true; _matrix_no_scale = false;}
    T      element(int i, int j) { return matrix.element(i, j);}

    T      getShiftX(void)   { return shift.x;}
    T      getShiftY(void)   { return shift.y;}
    T      getShiftZ(void)   { return shift.z;}
    T      getScaleX(void)   { return scale.x;}
    T      getScaleY(void)   { return scale.y;}
    T      getScaleZ(void)   { return scale.z;}
    T      getRotationS(void){ return rotate.s;}
    T      getRotationX(void){ return rotate.x;}
    T      getRotationY(void){ return rotate.y;}
    T      getRotationZ(void){ return rotate.z;}

    Vector<T>       getScale (void)   { return scale;}
    Quaternion<T>   getRotation(void) { return rotate;}
    Vector<T>       getShift (void)   { return shift;}
    Matrix<T>       getMatrix(void)   { return matrix;}
    Matrix<T>       getRotationMatrix(void);
    AffineTrans<T>  getInverseAffine(void);

    // operator * は コンポーネントが計算されていることが条件．
    // 下記関数は コンポ―テントが計算されていなくても良い．
    void   affineMatrixAfter (AffineTrans<T> a);  // *this = (*this) * a を Matrix のままで計算する．
    void   affineMatrixBefore(AffineTrans<T> a);  // *this = a * (*this) を Matrix のままで計算する．

    bool   isSetComponents(void) { if(isSetShift() || isSetScale() || isSetRotation()) return true; else return false;}
    bool   isSetShift(void){ return (shift !=Vector<T>());}
    bool   isSetScale(void){ return (scale !=Vector<T>((T)1.0, (T)1.0, (T)1.0));}
    bool   isSetRotation(void) { return (rotate!=Quaternion<T>());}
    /// スケールの成分が全て正 (JBXL_EPS 以上) か．鏡映 (負のスケール) は false になる．逆変換できるかの判定には isInvertible() を使う．
    bool   isNormal(void){ if(scale.x>=JBXL_EPS && scale.y>=JBXL_EPS && scale.z>=JBXL_EPS) return true; else return false;}
    /// スケールの成分の絶対値が全て JBXL_EPS 以上で有限か (成分から逆変換を計算できるか)．負のスケール (鏡映) も逆変換できる．
    bool   isInvertible(void){ return _invertible_scale(scale.x) && _invertible_scale(scale.y) && _invertible_scale(scale.z);}
    static bool _invertible_scale(T s) { T a = (s<(T)0.0) ? -s : s; return a>=(T)JBXL_EPS && a-a==(T)0.0;}  // a-a は NaN/Inf では 0 にならない

    Vector<T> execMatrixTrans(Vector<T> v);

    Vector<T> execTrans(Vector<T> v)    { return execShift(execRotation(execScale(v)));}
    Vector<T> execInvTrans(Vector<T> v) { return execInvScale(execInvRotation(execInvShift(v)));}

    Vector<T> execRotationScale(Vector<T> v)    { return execRotation(execScale(v));} 
    Vector<T> execInvRotationScale(Vector<T> v) { return execInvScale(execInvRotation(v));}
    //
    Vector<T> execShift(Vector<T> v)      { return Vector<T>(v.x+shift.x, v.y+shift.y, v.z+shift.z, (T)0.0, Min(v.c, shift.c));}
    Vector<T> execInvShift(Vector<T> v)   { return Vector<T>(v.x-shift.x, v.y-shift.y, v.z-shift.z, (T)0.0, Min(v.c, shift.c));}
    Vector<T> execScale(Vector<T> v)      { return Vector<T>(v.x*scale.x, v.y*scale.y, v.z*scale.z, (T)0.0, Min(v.c, scale.c));}
    Vector<T> execInvScale(Vector<T> v)   { return Vector<T>(v.x/scale.x, v.y/scale.y, v.z/scale.z, (T)0.0, Min(v.c, scale.c));}
    Vector<T> execRotation(Vector<T> v)   { return VectorRotation(v, rotate);}
    Vector<T> execInvRotation(Vector<T> v){ return VectorInvRotation(v, rotate);}

    // for debug
    void   printMatrix(void);
    void   printComponents(void);
};


template <typename T> inline void  freeAffineTrans(AffineTrans<T>*& affine)
{
    if (affine!=NULL){
        affine->free();
        delete(affine);
        affine = NULL;
    }
}


/// p の複製を new して返す．行列は p と共有しない（独立した複製）．返り値は freeAffineTrans() で解放する．
template <typename T> inline AffineTrans<T>*  newAffineTrans(AffineTrans<T> p)
{
    AffineTrans<T>* a = new AffineTrans<T>();
    a->free();          // コンストラクタが確保した行列（a だけが所有している）を解放してから複製する
    a->dup(p);
    return a;
}


/**
*dst を src の独立した複製で置き換える．*dst は new した AffineTrans（freeAffineTrans() で解放できるもの）か NULL．
src が *dst 自身，または *dst と行列を共有している場合でも，先に複製を作ってから古い *dst を解放するので安全．
*/
template <typename T> inline void  replaceAffineTrans(AffineTrans<T>*& dst, AffineTrans<T> src)
{
    AffineTrans<T>* a = newAffineTrans(src);
    freeAffineTrans(dst);
    dst = a;
}


/**
変換の合成：A*B => Bの変換 -> Aの変換

*/
template <typename T> inline AffineTrans<T> operator * (AffineTrans<T> a, AffineTrans<T> b)
{ 
    a.computeMatrix();
    b.computeMatrix();

    AffineTrans<T> affine;
    for (int i=1; i<=4; i++) {
        for (int j=1; j<=4; j++) {
            T sum = (T)0.0;
            for (int k=1; k<=4; k++) {
                sum += a.element(i, k) * b.element(k, j);
            }
            affine.element(i, j, sum);
        }
    }
    affine.computeComponents();

    return affine;
}



////////////////////////////////////////////////////////////////////////////////
// Affine Transfer
//

// AffineTrans のコピーを作る．マトリックスデータのメモリ部は共有しない．
// 自分が持っていた行列は解放しない（*this = p の後に呼ぶ使い方では，その行列は p のものなので解放できない）．
// 自分の行列を所有している場合は，先に free() すること．
template <typename T> void  AffineTrans<T>::dup(AffineTrans<T> a)
{
    *this = a;
    matrix.dup(a.matrix);

    return;
}


// 自分自身の コピーを作って返す．
template <typename T>  AffineTrans<T> AffineTrans<T>::dup(void)
{
    AffineTrans<T> affine;
    affine.free();      // コンストラクタが確保した行列（affine だけが所有している）を解放してから複製する
    affine.dup(*this);

    return affine;
}


// 有効な変換行列から左上の 3x3（回転とスケールを含む）を取り出す．
// 変換行列が無効なら，回転コンポーネントから回転行列を作る．
template <typename T> Matrix<T>  AffineTrans<T>::getRotationMatrix(void)
{
    Matrix<T> mt;

    if (matrix.element(4, 4)==(T)1.0) {
        mt.init(2, 3, 3);
        for (int j=1; j<=3; j++) { 
            for (int i=1; i<=3; i++) { 
                mt.element(i, j) = matrix.element(i, j);
            }
        }
    }
    else {
        mt = rotate.getRotMatrix();
    }

    return mt;
}


// 各コンポーテントの成分から，逆変換を定義する．
// 逆変換できない場合 (スケールの絶対値が JBXL_EPS 未満，非有限値) は単位変換を返す．
// 行列とコンポーネントのうち新しい方に合わせてから判定する（以前は古いコンポーネントで判定し，負のスケールも逆変換しなかった）．
//   - コンポーネントの方が新しい場合，または行列がスケール無しで作られている場合は，先に行列を計算し直す (execMatrixTrans() と同じ条件)．
//   - その後，行列からコンポーネントを計算し直す (従来どおり)．行列の列の長さが JBXL_EPS 未満の場合は computeComponents() が
//     コンポーネントを更新しないので，行列の列の長さも検査する．
// 行列がせん断を含む場合は，回転とスケールに分解できないので正確な逆変換にならない（従来からの制約）．
// 逆変換の行列は S^-1 R^-1 T^-1 で正確だが，等方でないスケールと軸に沿わない回転の場合は T*R*S の形で表せないので，
// 返した AffineTrans の成分による変換 (execTrans() 等) は不正確になる．行列による変換 (execMatrixTrans()) を使うこと（従来からの制約）．
template <typename T> AffineTrans<T>  AffineTrans<T>::getInverseAffine(void)
{
    AffineTrans<T> affine;
    if (need_compute_matrix() || (_matrix_no_scale && !_changed_matrix)) computeMatrix(true);
    computeComponents();
    for (int j=1; j<=3; j++) {
        T cl = (T)0.0;
        for (int i=1; i<=3; i++) cl += matrix.element(i, j)*matrix.element(i, j);
        if (!(cl>=(T)(JBXL_EPS*JBXL_EPS)) || cl-cl!=(T)0.0) return affine;
    }
    if (!isInvertible()) return affine;

    Matrix<T> rsz(2, 3, 3);
    rsz.element(1, 1) = (T)1.0/scale.x;
    rsz.element(2, 2) = (T)1.0/scale.y;
    rsz.element(3, 3) = (T)1.0/scale.z;

    Matrix<T> rot = (~rotate).getRotMatrix();      // 一時的な回転行列．使用後に解放する
    Matrix<T> rmt = rsz*rot;
    rot.free();

    affine.matrix.element(4, 4) = (T)1.0;
    for (int j=1; j<=3; j++) { 
        for (int i=1; i<=3; i++) { 
            affine.matrix.element(i, j) = rmt.element(i, j);
        }
    }
    rsz.free();
    rmt.free();

    Matrix<T> rst(2, 4, 4);
    rst.element(1, 1) = rst.element(2,2) = rst.element(3,3) = rst.element(4,4) = (T)1.0;
    rst.element(1, 4) = -shift.x;
    rst.element(2, 4) = -shift.y;
    rst.element(3, 4) = -shift.z;

    Matrix<T> mtx = affine.matrix*rst;
    affine.matrix.free();                           // affine はこの関数内で作ったもので，行列を共有していない
    affine.matrix = mtx;
    affine.computeComponents();

    rst.free();

    return affine;
}


/**
template <typename T> void  AffineTrans<T>::affineMatrixAfter(AffineTrans<T> a)

*this = (*this) * a を Matrix のままで計算する．
*/
template <typename T> void  AffineTrans<T>::affineMatrixAfter(AffineTrans<T> a)
{
    AffineTrans<T> affine;
    for (int i=1; i<=4; i++) {
        for (int j=1; j<=4; j++) {
            T sum = (T)0;
            for (int k=1; k<=4; k++) {
                sum += matrix.element(i, k) * a.element(k, j);
            }
            affine.element(i, j, sum);
        }
    }
    for (int i=1; i<=4; i++) {
        for (int j=1; j<=4; j++) {
            matrix.element(i, j) = affine.element(i, j);
        }
    }
    affine.free();
    computeComponents();
    return;
}


/**
template <typename T> void  AffineTrans<T>::affineMatrixBefore(AffineTrans<T> a)

*this = a * (*this) を Matrix のままで計算する．
*/
template <typename T> void  AffineTrans<T>::affineMatrixBefore(AffineTrans<T> a)
{
    AffineTrans<T> affine;
    for (int i=1; i<=4; i++) {
        for (int j=1; j<=4; j++) {
            T sum = (T)0;
            for (int k=1; k<=4; k++) {
                sum += a.element(i, k) * matrix.element(k, j);
            }
            affine.element(i, j, sum);
        }
    }
    for (int i=1; i<=4; i++) {
        for (int j=1; j<=4; j++) {
            matrix.element(i, j) = affine.element(i, j);
        }
    }
    affine.free();
    computeComponents();
    return;
}


// 各コンポーネントから，変換行列を計算する．
template <typename T> void   AffineTrans<T>::computeMatrix(bool with_scale)
{
    if (_changed_matrix) {
        PRINT_MESG("AffineTrans<T>::computeMatrix: ERROR: may destroy Matrix!\n");
    }

    Matrix<T> sz(2, 3, 3);
    if (with_scale) {
        sz.element(1, 1) = scale.x;
        sz.element(2, 2) = scale.y;
        sz.element(3, 3) = scale.z;
    }
    else {
        sz.element(1, 1) = (T)1.0;
        sz.element(2, 2) = (T)1.0;
        sz.element(3, 3) = (T)1.0;
    }
    
    matrix.clear();
    Matrix<T> rotation = rotate.getRotMatrix();
    Matrix<T> mt = rotation*sz;
    rotation.free();
    for (int j=1; j<=3; j++) { 
        for (int i=1; i<=3; i++) { 
            matrix.element(i, j) = mt.element(i, j);
        }
    }
    sz.free();
    mt.free();

    matrix.element(1, 4) = shift.x;
    matrix.element(2, 4) = shift.y;
    matrix.element(3, 4) = shift.z;
    matrix.element(4, 4) = (T)1.0;
    matrix.element(4, 1) = (T)0.0;
    matrix.element(4, 2) = (T)0.0;
    matrix.element(4, 3) = (T)0.0;

    _changed_matrix     = false;
    _changed_components = false;
    _matrix_no_scale    = !with_scale;
    return;
}


// 変換行列から，各コンポーネントを再計算する．
template <typename T> void   AffineTrans<T>::computeComponents(void)
{
    if (_changed_components) {
        PRINT_MESG("AffineTrans<T>::computeComponents: ERROR: may destroy Components!\n");
    }

    T sx, sy, sz; 
    sx = sy = sz = (T)0.0;
    for (int i=1; i<=3; i++) {
        sx += matrix.element(i, 1)*matrix.element(i, 1);
        sy += matrix.element(i, 2)*matrix.element(i, 2);
        sz += matrix.element(i, 3)*matrix.element(i, 3);
    }
    sx = (T)sqrt(sx); 
    sy = (T)sqrt(sy); 
    sz = (T)sqrt(sz); 
    if (sx<JBXL_EPS || sy<JBXL_EPS || sz<JBXL_EPS) return;
    // 線形部分の行列式が負（鏡映）の場合は，x のスケールを負にする．残りが回転行列になり，computeMatrix() で元の行列に戻る
    // （以前は鏡映が失われていた）．行列式が正の場合は変わらない
    T det = matrix.element(1,1)*(matrix.element(2,2)*matrix.element(3,3) - matrix.element(2,3)*matrix.element(3,2))
          - matrix.element(1,2)*(matrix.element(2,1)*matrix.element(3,3) - matrix.element(2,3)*matrix.element(3,1))
          + matrix.element(1,3)*(matrix.element(2,1)*matrix.element(3,2) - matrix.element(2,2)*matrix.element(3,1));
    if (det<(T)0.0) sx = -sx;
    scale.set(sx, sy, sz);

    //
    Matrix<T> mt = getRotationMatrix();

    for (int i=1; i<=3; i++) {
        mt.element(i, 1) /= sx;
        mt.element(i, 2) /= sy;
        mt.element(i, 3) /= sz;
    }
    rotate = RotMatrix2Quaternion<T>(mt);    
    mt.free();
    //
    shift.set(matrix.element(1,4), matrix.element(2,4), matrix.element(3,4));

    _changed_matrix     = false;
    _changed_components = false;
    _matrix_no_scale    = false;
    return;
}


// 変換行列を用いて，ベクトルを変換する．
template <typename T> Vector<T>  AffineTrans<T>::execMatrixTrans(Vector<T> v)
{
    // コンポーネントが変更されている場合と，行列がスケールなし (computeMatrix(false)) で作られている場合は，
    // スケールを含めて計算し直す．行列を直接設定した場合 (_changed_matrix) はその行列を使う．
    if (need_compute_matrix() || (_matrix_no_scale && !_changed_matrix)) computeMatrix(true);

    Matrix<T> mv(1, 4);
    mv.mx[0] = v.x;
    mv.mx[1] = v.y;
    mv.mx[2] = v.z;
    mv.mx[3] = (T)1.0;

    Matrix<T> mt = matrix * mv;
    Vector<T> vct;
    vct.x = mt.mx[0];
    vct.y = mt.mx[1];
    vct.z = mt.mx[2];

    mt.free();
    mv.free();
    
    return vct;
}


template <typename T> void  AffineTrans<T>::printMatrix(void)
{
    for(int j=1; j<=4; j++) {
        for(int i=1; i<=4; i++) {
            T element = matrix.element(i, j);
            print_message(" %g ", element);
        }
        print_message("\n");
    }
    return;
}


template <typename T> void  AffineTrans<T>::printComponents(void)
{
    print_message("shift = (%g, %g, %g)\n", shift.x, shift.y, shift.z);
    print_message("scale = (%g, %g, %g)\n", scale.x, scale.y, scale.z);
    print_message("rot   = (%g, %g, %g, %g)\n", rotate.s, rotate.x, rotate.y, rotate.z);
}



}        // namespace


#endif 

