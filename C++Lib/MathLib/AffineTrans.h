#ifndef  __JBXL_CPP_AFFINETRANS_H_
#define  __JBXL_CPP_AFFINETRANS_H_

/**
@brief    拡大縮小，回転，平行移動の成分と 4x4 の変換行列を持つアフィン変換のテンプレートクラス AffineTrans
@file     AffineTrans.h
@author   Fumi.Iseki (C)

成分と行列の相互変換，変換の合成，逆変換，ベクトルへの適用を行う．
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
    <ul>
    <li>コンストラクタは 4x4 の単位行列を確保する．デストラクタは解放しない．不要になったら free() を呼ぶ．</li>
    <li>代入とコピーは浅いコピーで，行列のメモリを共有する．共有しているどちらか一方だけを free() すること．</li>
    <li>init() は既存の行列を解放せずに確保し直す（共有している場合のため）．自分の行列を所有している
      ことが明らかな場合に単位変換へ戻すには reset() を使う．</li>
    <li>dup(a) は既存の行列を解放せずに a の複製を持つ（*this = p の後に呼ぶ使い方があるため）．
      自分の行列を所有している場合は，先に free() するか，newAffineTrans()，dup(void)，replaceAffineTrans() を使う．</li>
    <li>operator *，getInverseAffine()，dup(void) が返す AffineTrans の行列は，受け取った側が所有する．</li>
    </ul>

行列と成分（shift, scale, rotate）の同期について
    <ul>
    <li>成分を変更すると _changed_components，行列を直接変更 (setMatrix()，element(i, j, v)) すると _changed_matrix が立つ．</li>
    <li>「最新の行列」(getLatestMatrix()) は，成分の方が新しい場合（_changed_components だけが立っている場合），又は行列が
      computeMatrix(false) でスケールなしに作られている場合は成分から作った行列，それ以外（両方のフラグが立っている場合を含む）は
      保持している行列とする．operator *，affineMatrixAfter()，affineMatrixBefore()，execMatrixTrans()，getInverseAffine()，
      isInvertible() は最新の行列を使う．operator * と getLatestMatrix() は入力の行列や成分を変更しない．</li>
    <li>行列はせん断を含むことができるが，成分（回転・スケール・平行移動）では表せない．computeComponents() はせん断を含む行列では
      近似の成分を計算する（行列は変更しない）．成分による変換 (execTrans() 等) は近似になるので，行列による変換 (execMatrixTrans()) を使うこと．
      行列の積 (operator *，affineMatrixAfter/Before()) と逆行列 (getInverseAffine()) は，せん断を含む行列をそのまま正確に扱う．
      逆行列の計算に成功しても，成分への分解 (computeComponents()) が成功するとは限らない．</li>
    </ul>

行列の契約
    <ul>
    <li>扱う行列はアフィン変換で，第4行は (0, 0, 0, 1) とする．第4行がそれ以外の行列（射影変換）は成分に分解しない（computeComponents() が false）．
      行列の積と逆行列は 4x4 の行列として計算する．</li>
    </ul>

不正値とメモリ確保の失敗の扱い
    <ul>
    <li>有限でない値は行列の演算でそのまま伝わる（積，execMatrixTrans() の結果）．成分は更新しない（computeComponents() が false で，
      行列の方が新しい状態 (_changed_matrix) が残る）．getLatestMatrix() は有限でない値があると false を返すので，それで検出できる．
      getInverseAffine() は失敗 (*ok=false，単位変換)，affineMatrixAfter/Before() は false を返す．</li>
    <li>行列を確保できないために結果が分からない場合は，エラー状態 (is_error() が true) にする．エラー状態の AffineTrans は，
      getLatestMatrix() と isAffineMatrix() が false，isInvertible() が false，getInverseAffine() が失敗 (*ok=false) になり，
      operator * と affineMatrixAfter/Before() の結果にも伝わる（成功した単位変換と区別できる）．
        <ul>
        <li>operator * は，結果の行列を確保できない場合，又は a, b がエラー状態の場合に，行列の無いエラー状態の単位変換を返す．
          一部分だけの行列は作らない．</li>
        <li>affineMatrixAfter/Before() は，行列を確保できない場合，又は自分か a がエラー状態の場合に，エラー状態にして false を返す．</li>
        <li>getInverseAffine() は，自分がエラー状態の場合と，結果の行列を確保できない場合にエラー状態の単位変換を返す．</li>
        <li>dup() で行列を複製できなかった場合（複製元が行列を持っている場合）もエラー状態になる．</li>
        <li>setMatrix()，element(i, j, v) で，行列が無く，確保もできない場合（設定する要素が失われる）もエラー状態になる (false を返す)．
          エラー状態では，setMatrix() は何もせずに false を返す．free() 等で解除してから全ての要素を設定し直すこと．</li>
        </ul>
      エラー状態は init()，reset()，clear()，set()，free() で解除する（成分の setShift() 等，computeMatrix()，setMatrix() では解除しない）．
      free() の後の行列の無い通常の状態（成分から行列を作る）は，エラー状態ではない．成分が全て分かっているので，computeMatrix() で
      行列を確保できなくても（行列は無いまま）最新の行列 (getLatestMatrix()) は成分から作れる．個別の要素を失った状態とは区別する．</li>
    <li>エラー状態の execMatrixTrans() は，成分から作った行列（多くは単位変換）で変換するので，結果を使う前に is_error() で確認すること．</li>
    <li>行列の積が有限なアフィン行列でも，成分に分解できない（特異，退化）場合がある．その場合，affineMatrixAfter/Before() は false，
      isAffineMatrix() は true で，行列の方が新しい状態 (is_changed_matrix()) が残る．この状態で computeMatrix() を呼ぶと，
      古い成分から行列を作り直してしまうので呼ばないこと．</li>
    </ul>

型
    <ul>
    <li>行列の分解 (computeComponents())，逆行列 (getInverseAffine()，isInvertible())，回転の正規化は浮動小数点型 (float，double) を対象とする．
      整数型では，computeComponents() は常に false（分解しない），逆行列はコンパイルエラー (Matrix4Inverse() の static_assert) になる．
      整数型の成分による変換 (execInvScale() 等) は，スケールが 0 の場合に 0 除算になるので，呼出し側で確認すること．</li>
    </ul>

回転
    <ul>
    <li>回転の成分 rotate の信頼度 c が負（無効な回転）の場合は，成分からの行列 (computeMatrix()，getLatestMatrix()) でも
      成分による変換 (execRotation() 等) でも単位回転として扱う（c は保持する）．</li>
    </ul>
*/
template <typename T=double> class  DllExport AffineTrans
{
private:
    Matrix<T>        matrix;        ///< Matrix(2, 4, 4); 2次元 4x4行列 

    Vector<T>        shift;
    Vector<T>        scale;
    Quaternion<T>    rotate;

private:
    bool             _changed_matrix;
    bool             _changed_components;
    bool             _matrix_no_scale;      ///< matrix は computeMatrix(false) で作られた (スケールを含まない)
    bool             _error;                ///< エラー状態 (行列を確保できず，結果が分からない)

public:
    AffineTrans(void) { init();}
    virtual ~AffineTrans(void) {}

    /// 単位変換にする (初回の状態設定)．既に持っている行列は解放しない (getMatrix() などで共有されている場合がある)．
    /// 行列を確保できない場合も全てのフラグを初期化する（以前は _matrix_no_scale が未初期化のまま残り，コピーで不定値を読んでいた）．
    void   init(void) { initComponents(); matrix = Matrix<T>(2, 4, 4); _changed_matrix = false; _matrix_no_scale = false; _error = false; computeMatrix();}
    void   setup(void){ init();}   ///< init() と同じ
    /// 自分が所有している行列を解放してから単位変換にする．行列を他と共有している場合は使わないこと．
    /// free() の後や，コンストラクタの直後でも使える（free() は行列が無ければ何もしない）．
    void   reset(void){ free(); init();}
    void   initComponents(void) { initScale(); initRotation(); initShift();}   ///< 成分（拡大縮小，回転，平行移動）だけを単位変換にする

    void   set(Vector<T> s, Quaternion<T> q, Vector<T> t) { scale = s; shift = t, rotate = q; _error = false; computeMatrix();}   ///< 成分（拡大縮小，回転，平行移動）を設定し，行列を計算する
    void   free(void) { initComponents(); matrix.free(); _changed_matrix = false; _changed_components = false; _matrix_no_scale = false; _error = false;}   ///< 行列を解放し，成分を単位変換にする．行列を共有している場合は，どれか 1つだけで呼ぶ
    void   clear(void){ initComponents(); matrix.clear(); _changed_matrix = false; _error = false; computeMatrix();}   ///< 行列を解放せずに，単位変換にする
    void   dup(AffineTrans<T> a);   ///< a の独立した複製にする．今の行列は解放しない
    AffineTrans<T>  dup(void);   ///< 自分の独立した複製を返す．要 free()

    void   clean_matrix(void)           { _changed_matrix = false;}   ///< 行列を変更したという印を消す
    void   clean_components(void)       { _changed_components = false;}   ///< 成分を変更したという印を消す
    void   changed_matrix(void)         { _changed_matrix = true;}   ///< 行列を変更したという印を付ける
    void   changed_components(void)     { _changed_components = true;}   ///< 成分を変更したという印を付ける
    bool   is_changed_matrix(void)      { return _changed_matrix;}        ///< true なら computeComponents() を実行する（推奨）
    bool   is_changed_components(void)  { return _changed_components;}    ///< true なら computeMatrix() を実行する（推奨）
    bool   need_compute_matrix(void)    { return ( _changed_components && !_changed_matrix);}   ///< 成分だけが変更されていて，行列の計算が必要か
    bool   need_compute_components(void){ return (!_changed_components &&  _changed_matrix);}   ///< 行列だけが変更されていて，成分の計算が必要か
    /// エラー状態 (行列を確保できず，結果が分からない) か．
    bool   is_error(void)               { return _error;}
    void   _set_error(void)             { _error = true;}

    void   computeMatrix(bool with_scale = true);
    bool   computeComponents(void);
    bool   getLatestMatrix(T m[4][4]);
    void   _components_matrix(T m[4][4], bool with_scale);
    bool   _valid_matrix(void) { return matrix.n==2 && matrix.r==16 && matrix.sz!=NULL && matrix.mx!=NULL && matrix.sz[0]==4 && matrix.sz[1]==4;}

    void   initShift(void) { shift.init(); _changed_components = true;}   ///< 平行移動を 0 にする
    void   initScale(void) { scale.set((T)1.0, (T)1.0, (T)1.0); _changed_components = true;}   ///< スケールを 1 にする
    void   initRotation(void) { rotate.init(); _changed_components = true;}   ///< 回転を無しにする

    void   setShift(T x, T y, T z) { shift.set(x, y, z); _changed_components = true;}   ///< 平行移動を設定する
    void   setScale(T x, T y, T z) { scale.set(x, y, z); _changed_components = true;}   ///< スケールを設定する
    void   setRotation(T s, T x, T y, T z) { rotate.set(s, x, y, z); _changed_components = true;}   ///< 回転をクォータニオンの成分で設定する．正規化はしない

    void   setShift(Vector<T> v) { shift = v; _changed_components = true;}   ///< 平行移動を設定する
    void   setScale(Vector<T> v) { scale = v; _changed_components = true;}   ///< スケールを設定する
    void   setRotation(Quaternion<T> q) { rotate = q; _changed_components = true;}   ///< 回転を設定する

    void   addShift(T x, T y, T z) { shift.x += x; shift.y += y; shift.z += z; _changed_components = true;}   ///< 平行移動を加える
    void   addScale(T x, T y, T z) { scale.x *= x; scale.y *= y; scale.z *= z; _changed_components = true;}   ///< スケールを掛ける（加算ではない）
    void   addRotation(T s, T x, T y, T z) { Quaternion<T> q(s, x, y, z); rotate = q*rotate; _changed_components = true;}   ///< 現在の回転の後に，クォータニオン (s, x, y, z) の回転を加える

    /// 平行移動に v を加える．
    void   addShift(Vector<T> v) { shift = shift + v; _changed_components = true;}
    /// スケールに v を掛ける（加算ではない）．
    void   addScale(Vector<T> v) { addScale(v.x, v.y, v.z);}
    /// 現在の回転の後に q の回転を加える．
    void   addRotation(Quaternion<T> q) { rotate = q*rotate; _changed_components = true;}

    /// 行列の要素 (i, j は 1〜4) を設定する．設定できた場合は true．
    /// 行列が無い場合 (free() の後，確保失敗) は，先に成分から行列を作る．行列を確保できない場合は，設定する要素が失われるので
    /// エラー状態にして false（以前は何もせずに戻ったので，次の要素の設定が成功すると，欠けた行列が正しいものとして扱われた）．
    /// エラー状態の場合と，添字が範囲外の場合も false で，何も変更しない（範囲外の添字は以前は Matrix の err に書き込んでいた）．
    bool   setMatrix(int i, int j, T v) {
               if (_error || i<1 || i>4 || j<1 || j>4) return false;
               if (!_valid_matrix()) computeMatrix();
               if (!_valid_matrix()) { _error = true; return false;}
               matrix.element(i, j) = v; _changed_matrix = true; _matrix_no_scale = false; return true;}
    T      getMatrix(int i, int j) { return matrix.element(i, j);}   ///< 行列の要素を返す．i，j は 1～4
    bool   element(int i, int j, T v) { return setMatrix(i, j, v);}   ///< setMatrix() と同じ
    T      element(int i, int j) { return matrix.element(i, j);}   ///< 行列の要素を返す．i，j は 1～4

    T      getShiftX(void)   { return shift.x;}   ///< 平行移動の x
    T      getShiftY(void)   { return shift.y;}   ///< 平行移動の y
    T      getShiftZ(void)   { return shift.z;}   ///< 平行移動の z
    T      getScaleX(void)   { return scale.x;}   ///< スケールの x
    T      getScaleY(void)   { return scale.y;}   ///< スケールの y
    T      getScaleZ(void)   { return scale.z;}   ///< スケールの z
    T      getRotationS(void){ return rotate.s;}   ///< 回転のクォータニオンのスカラー部
    T      getRotationX(void){ return rotate.x;}   ///< 回転のクォータニオンの x
    T      getRotationY(void){ return rotate.y;}   ///< 回転のクォータニオンの y
    T      getRotationZ(void){ return rotate.z;}   ///< 回転のクォータニオンの z

    Vector<T>       getScale (void)   { return scale;}   ///< スケール
    Quaternion<T>   getRotation(void) { return rotate;}   ///< 回転
    Vector<T>       getShift (void)   { return shift;}   ///< 平行移動
    Matrix<T>       getMatrix(void)   { return matrix;}   ///< 保持している行列を返す．領域は共有しているので，返された方を free() しないこと
    Matrix<T>       getRotationMatrix(void);   ///< 左上の 3x3 の行列を新しく作って返す．要 free()．行列が有効ならスケールを含む
    AffineTrans<T>  getInverseAffine(bool* ok = NULL);   ///< 逆変換を返す．要 free()．成功したかは ok に入る．失敗すると単位変換を返す

    // operator * と下記関数は，最新の行列（getLatestMatrix()）の積を計算する．
    // 下記関数は，行列と成分を更新できた場合に true．行列を確保できない場合，自分か a がエラー状態の場合 (エラー状態にする)，
    // 結果の行列から成分を計算できない場合（有限でない，特異，射影．行列は更新して _changed_matrix が残る）は false．
    // 失敗の種類は is_error() と isAffineMatrix() で区別できる．
    bool   affineMatrixAfter (AffineTrans<T> a);  // *this = (*this) * a を Matrix のままで計算する．
    bool   affineMatrixBefore(AffineTrans<T> a);  // *this = a * (*this) を Matrix のままで計算する．

    bool   isSetComponents(void) { if(isSetShift() || isSetScale() || isSetRotation()) return true; else return false;}   ///< 成分のどれかが単位変換でないか
    bool   isSetShift(void){ return (shift !=Vector<T>());}   ///< 平行移動が 0 でないか
    bool   isSetScale(void){ return (scale !=Vector<T>((T)1.0, (T)1.0, (T)1.0));}   ///< スケールが 1 でないか
    bool   isSetRotation(void) { return (rotate!=Quaternion<T>());}   ///< 回転が設定されているか
    /// スケールの成分が全て正 (JBXL_EPS 以上) か．鏡映 (負のスケール) は false になる．逆変換できるかの判定には isInvertible() を使う．
    bool   isNormal(void){ if(scale.x>=JBXL_EPS && scale.y>=JBXL_EPS && scale.z>=JBXL_EPS) return true; else return false;}
    /// 最新の行列 (getLatestMatrix()) が有限で，逆行列を計算できるか (Matrix4Inverse())．負のスケール (鏡映) も逆変換できる．
    /// 以前はスケールの成分だけで判定していたので，各列の長さが 0 でない特異な行列 (せん断) でも true になっていた．
    bool   isInvertible(void){ T m[4][4], inv[4][4]; if (!getLatestMatrix(m)) return false; return Matrix4Inverse(m, inv);}
    /// 最新の行列 (getLatestMatrix()) が有限で，第4行が (0, 0, 0, 1) のアフィン行列か．エラー状態なら false．
    /// 成分に分解できるか（特異でないか）は問わない．
    bool   isAffineMatrix(void){ T m[4][4]; if (!getLatestMatrix(m)) return false; return m[3][0]==(T)0.0 && m[3][1]==(T)0.0 && m[3][2]==(T)0.0 && m[3][3]==(T)1.0;}
    static bool _invertible_scale(T s) { T a = (s<(T)0.0) ? -s : s; return a>=(T)JBXL_EPS && a-a==(T)0.0;}  ///< a-a は NaN/Inf では 0 にならない

    Vector<T> execMatrixTrans(Vector<T> v);   ///< 行列による変換．せん断を含む場合はこちらを使う

    /// 成分による変換．スケール，回転，平行移動の順に適用する．せん断を含む行列の場合は近似になるので execMatrixTrans() を使う．
    Vector<T> execTrans(Vector<T> v)    { return execShift(execRotation(execScale(v)));}
    /// 成分による逆変換．平行移動，回転，スケールの順に，それぞれの逆変換を適用する．スケールが 0 の成分は検査しない．
    Vector<T> execInvTrans(Vector<T> v) { return execInvScale(execInvRotation(execInvShift(v)));}

    Vector<T> execRotationScale(Vector<T> v)    { return execRotation(execScale(v));}   ///< スケール，回転の順に適用する．平行移動はしない
    Vector<T> execInvRotationScale(Vector<T> v) { return execInvScale(execInvRotation(v));}   ///< execRotationScale() の逆変換
    //
    Vector<T> execShift(Vector<T> v)      { return Vector<T>(v.x+shift.x, v.y+shift.y, v.z+shift.z, (T)0.0, Min(v.c, shift.c));}   ///< 平行移動だけを適用する
    Vector<T> execInvShift(Vector<T> v)   { return Vector<T>(v.x-shift.x, v.y-shift.y, v.z-shift.z, (T)0.0, Min(v.c, shift.c));}   ///< 平行移動の逆変換
    Vector<T> execScale(Vector<T> v)      { return Vector<T>(v.x*scale.x, v.y*scale.y, v.z*scale.z, (T)0.0, Min(v.c, scale.c));}   ///< スケールだけを適用する
    Vector<T> execInvScale(Vector<T> v)   { return Vector<T>(v.x/scale.x, v.y/scale.y, v.z/scale.z, (T)0.0, Min(v.c, scale.c));}   ///< スケールの逆変換．0 の成分は検査しない
    Vector<T> execRotation(Vector<T> v)   { return VectorRotation(v, rotate);}   ///< 回転だけを適用する
    Vector<T> execInvRotation(Vector<T> v){ return VectorInvRotation(v, rotate);}   ///< 回転の逆変換

    /// for debug
    void   printMatrix(void);
    void   printComponents(void);
};


/// new した AffineTrans を解放し，ポインタを NULL にする．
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
<code>*dst</code> を src の独立した複製で置き換える．*dst は new した AffineTrans（freeAffineTrans() で解放できるもの）か NULL．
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

a, b の最新の行列 (getLatestMatrix()) の積を返す．a, b（と行列を共有している元のオブジェクト）は変更しない．@n
以前は a, b（浅いコピー）に computeMatrix() を呼んでいたので，元のオブジェクトの行列が成分から作り直した行列で
上書きされ，せん断を含む行列（非等方スケールと回転の合成など）が失われていた．@n
結果の成分は computeComponents() で計算する（せん断を含む場合は近似）．@n
a, b に有限でない値がある場合は，積の行列にそのまま伝わり，成分は計算しない（結果の getLatestMatrix() が false になる）．@n
結果の行列を確保できない場合，及び a, b がエラー状態の場合は，行列の無いエラー状態 (is_error()) の単位変換を返す
（一部分だけの行列を作らない．成功した単位変換と区別できる）．
*/
template <typename T> inline AffineTrans<T> operator * (AffineTrans<T> a, AffineTrans<T> b)
{ 
    T ma[4][4], mb[4][4], mc[4][4];
    a.getLatestMatrix(ma);
    b.getLatestMatrix(mb);
    Matrix4Multiply(ma, mb, mc);        // 以前と同じ順序で積和を計算する

    AffineTrans<T> affine;
    if (!affine._valid_matrix()) affine.computeMatrix();    // コンストラクタで確保できなかった場合は，もう一度だけ確保を試す
    if (!affine._valid_matrix() || a.is_error() || b.is_error()) {  // メモリ不足，又はエラー状態の入力: 行列の無いエラー状態の単位変換
        affine.free();
        affine._set_error();
        return affine;
    }

    for (int i=1; i<=4; i++) {
        for (int j=1; j<=4; j++) {
            affine.element(i, j, mc[i-1][j-1]);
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
    if (a._valid_matrix() && !_valid_matrix()) _error = true;     // 行列を複製できなかった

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

    if (_valid_matrix() && matrix.element(4, 4)==(T)1.0) {
        mt.init(2, 3, 3);
        if (mt.mx==NULL) return mt;     // メモリ不足: 空のマトリックス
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


// 逆変換を返す．最新の行列 (getLatestMatrix()) の逆行列を，部分ピボット選択付きの Gauss-Jordan 法 (Matrix4Inverse()) で正確に計算する．
// 逆変換できない場合 (特異 (ピボットの絶対値が JBXL_EPS 未満)，又は有限でない) は単位変換を返す（従来どおり）．
// ok が NULL でなければ，成功の場合は *ok=true，逆変換できない場合は *ok=false にする．
//   - 従来どおり，先に自分自身の行列と成分を同期する（成分の方が新しい場合，又は行列がスケール無しで作られている場合は computeMatrix(true)，
//     その後 computeComponents()）．
//   - 以前は成分 (S^-1 R^-1 T^-1) から逆行列を作っていたので，せん断を含む行列では不正確になり，各列の長さが 0 でない特異な行列でも
//     逆行列でない行列を返していた．
//   - 返す AffineTrans の成分は逆行列から computeComponents() で計算する．逆変換が回転・スケール・平行移動に分解できない場合
//     （等方でないスケールと軸に沿わない回転，せん断）は成分による変換 (execTrans() 等) は近似になるので，行列による変換
//     (execMatrixTrans()) を使うこと．
//   - *ok が true でも，成分への分解に成功したとは限らない（第4行が (0, 0, 0, 1) でない場合など）．分解できなかった場合は，返す AffineTrans の
//     is_changed_matrix() が true（行列の方が新しい）になる．
//   - 自分がエラー状態の場合と，結果の行列を確保できない場合は，エラー状態 (is_error()) の単位変換を返す (*ok=false)．
template <typename T> AffineTrans<T>  AffineTrans<T>::getInverseAffine(bool* ok)
{
    if (ok!=NULL) *ok = false;

    AffineTrans<T> affine;
    if (_error) {                       // エラー状態: 結果も分からない
        affine.free();
        affine._set_error();
        return affine;
    }
    if (need_compute_matrix() || (_matrix_no_scale && !_changed_matrix)) computeMatrix(true);
    computeComponents();

    T m[4][4], inv[4][4];
    if (!getLatestMatrix(m)) return affine;
    if (!Matrix4Inverse(m, inv)) return affine;
    if (!affine._valid_matrix()) affine.computeMatrix();    // コンストラクタで確保できなかった場合は，もう一度だけ確保を試す
    if (!affine._valid_matrix()) {      // メモリ不足
        affine.free();
        affine._set_error();
        return affine;
    }

    for (int i=1; i<=4; i++) {
        for (int j=1; j<=4; j++) affine.matrix.element(i, j) = inv[i-1][j-1];
    }
    affine._changed_matrix     = true;
    affine._changed_components = false;
    affine._matrix_no_scale    = false;
    affine.computeComponents();     // 計算できない場合は _changed_matrix が立ったまま (行列の方が新しい)

    if (ok!=NULL) *ok = true;
    return affine;
}


/**
<code>template &lt;typename T&gt; void  AffineTrans&lt;T&gt;::affineMatrixAfter(AffineTrans&lt;T&gt; a)</code>

<code>*this = (*this) * a</code> を Matrix のままで計算する．@n
自分と a の最新の行列 (getLatestMatrix()) を使う（以前は保持している行列をそのまま使ったので，setShift() 等の直後
(computeMatrix() の前) では成分の変更が失われていた）．a は変更しない．結果の行列から成分を計算する．@n
行列と成分を更新できた場合は true．行列を確保できない場合，及び自分か a がエラー状態の場合は，エラー状態 (is_error()) にして false．
結果の行列から成分を計算できない場合（有限でない値，特異，第4行が (0, 0, 0, 1) でない）は，行列だけを更新して false
（行列の方が新しい状態 (_changed_matrix) が残る）．失敗の種類は is_error() と isAffineMatrix() で区別できる．
false の場合に computeMatrix() を呼ぶと古い成分から行列を作り直すので，呼ばないこと．
*/
template <typename T> bool  AffineTrans<T>::affineMatrixAfter(AffineTrans<T> a)
{
    if (_error || a.is_error()) {       // エラー状態が伝わる
        _error = true;
        return false;
    }
    T m1[4][4], m2[4][4], mc[4][4];
    getLatestMatrix(m1);
    a.getLatestMatrix(m2);
    Matrix4Multiply(m1, m2, mc);
    if (!_valid_matrix()) {             // 行列が無い (free() の後，確保失敗)
        Matrix<T> mt(2, 4, 4);
        if (mt.mx==NULL) {              // メモリ不足: 結果が分からないのでエラー状態にする
            _error = true;
            return false;
        }
        matrix = mt;
    }
    for (int i=1; i<=4; i++) {
        for (int j=1; j<=4; j++) {
            matrix.element(i, j) = mc[i-1][j-1];
        }
    }
    _changed_matrix     = true;         // 成分の変更は行列に取り込んだ
    _changed_components = false;
    _matrix_no_scale    = false;
    return computeComponents();         // false なら行列の方が新しい状態 (_changed_matrix) が残る
}


/**
<code>template &lt;typename T&gt; void  AffineTrans&lt;T&gt;::affineMatrixBefore(AffineTrans&lt;T&gt; a)</code>

<code>*this = a * (*this)</code> を Matrix のままで計算する．最新の行列の扱い，戻り値は affineMatrixAfter() と同じ．
*/
template <typename T> bool  AffineTrans<T>::affineMatrixBefore(AffineTrans<T> a)
{
    if (_error || a.is_error()) {
        _error = true;
        return false;
    }
    T m1[4][4], m2[4][4], mc[4][4];
    a.getLatestMatrix(m1);
    getLatestMatrix(m2);
    Matrix4Multiply(m1, m2, mc);
    if (!_valid_matrix()) {
        Matrix<T> mt(2, 4, 4);
        if (mt.mx==NULL) {
            _error = true;
            return false;
        }
        matrix = mt;
    }
    for (int i=1; i<=4; i++) {
        for (int j=1; j<=4; j++) {
            matrix.element(i, j) = mc[i-1][j-1];
        }
    }
    _changed_matrix     = true;
    _changed_components = false;
    _matrix_no_scale    = false;
    return computeComponents();
}


// 各コンポーネントから，行列の要素 m[4][4] を計算する（行列，成分，フラグは変更しない）．
// computeMatrix() と同じ計算（回転のクォータニオンは getRotMatrix() と同じ条件で正規化した複製を使う）．
// 無効な回転 (rotate.c<0) は単位回転とする (getRotMatrix()，VectorRotation() と同じ)．
template <typename T> void  AffineTrans<T>::_components_matrix(T m[4][4], bool with_scale)
{
    Quaternion<T> q = rotate;
    if (q.c<(T)0.0) q.init(q.c);
    else if (q.n!=(T)1.0 || !q._is_unit_norm()) q.normalize();
    T r[3][3], sc[3][3];
    _QuaternionRotMatrix3(q, r);
    for (int i=0; i<3; i++) for (int j=0; j<3; j++) sc[i][j] = (T)0.0;
    if (with_scale) {
        sc[0][0] = scale.x;
        sc[1][1] = scale.y;
        sc[2][2] = scale.z;
    }
    else {
        sc[0][0] = sc[1][1] = sc[2][2] = (T)1.0;
    }
    for (int i=0; i<3; i++) {
        for (int j=0; j<3; j++) {
            T st = (T)0;
            for (int k=0; k<3; k++) st = st + r[i][k]*sc[k][j];       // Matrix の operator * と同じ順序で計算する
            m[i][j] = st;
        }
    }
    m[0][3] = shift.x;
    m[1][3] = shift.y;
    m[2][3] = shift.z;
    m[3][0] = m[3][1] = m[3][2] = (T)0.0;
    m[3][3] = (T)1.0;
}


// 最新の行列を m[4][4] に返す．自分自身（行列，成分，フラグ）は変更しない．
// 成分の方が新しい場合（_changed_components だけが立っている場合），行列がスケールなし (computeMatrix(false)) で作られている場合，
// 行列が無い場合 (free() の後，確保失敗) は成分から作った行列．それ以外は保持している行列．
// 全ての要素が有限なら true．エラー状態 (is_error()) の場合は，成分から作った行列を返して false．
/// 最新の行列を m に取り出す．このオブジェクトは変更しない．行列に有限でない値がある場合と，エラー状態の場合は false．
template <typename T> bool  AffineTrans<T>::getLatestMatrix(T m[4][4])
{
    if (_error) {
        _components_matrix(m, true);
        return false;
    }
    if (!_valid_matrix() || (_changed_components && !_changed_matrix) || (_matrix_no_scale && !_changed_matrix)) {
        _components_matrix(m, true);
    }
    else {
        for (int i=0; i<4; i++) {
            for (int j=0; j<4; j++) m[i][j] = matrix.element(i+1, j+1);
        }
    }
    return Matrix4Finite(m);
}


// 各コンポーネントから，変換行列を計算する．回転のクォータニオンは getRotMatrix() と同じ条件で正規化する（従来どおり）．
// 無効な回転 (rotate.c<0) は正規化せずに (c を保持して) 単位回転とする．
// 行列が無い場合 (free() の後，確保失敗) は確保する．確保できない場合は何もしない．
/// 成分（スケール，回転，平行移動）から行列を作り直す．with_scale が false ならスケールを含めない．
template <typename T> void   AffineTrans<T>::computeMatrix(bool with_scale)
{
    if (_changed_matrix) {
        PRINT_MESG("AffineTrans<T>::computeMatrix: ERROR: may destroy Matrix!\n");
    }

    if (rotate.c>=(T)0.0 && (rotate.n!=(T)1.0 || !rotate._is_unit_norm())) rotate.normalize();
    if (!_valid_matrix()) {     // 行列が無いので，共有もしていない
        Matrix<T> mt(2, 4, 4);
        if (mt.mx==NULL) return;
        matrix = mt;
    }

    T m[4][4];
    _components_matrix(m, with_scale);
    for (int i=1; i<=4; i++) {
        for (int j=1; j<=4; j++) matrix.element(i, j) = m[i-1][j-1];
    }

    _changed_matrix     = false;
    _changed_components = false;
    _matrix_no_scale    = !with_scale;
    return;
}


// 変換行列から，各コンポーネントを再計算する．
// 計算できた場合は true．次の場合は false で，成分 (scale, rotate, shift) とフラグは変更しない．
//   - 整数型（分解は浮動小数点型が対象．以前は (T)JBXL_EPS が 0 になり，長さ 0 の列で 0 除算になった）．
//   - エラー状態 (is_error())．
//   - 行列が無い，又は 4x4 の要素に有限でない値がある．
//   - 第4行が (0, 0, 0, 1) でない（射影変換はアフィン変換として分解しない．以前は m44 が 1 でない場合に現在の回転を使って分解していた）．
//   - 線形部分（左上の 3x3）の列の長さが JBXL_EPS 未満，又は double の範囲を越える（退化）．
//   - 列を正規化した行列の行列式の絶対値が JBXL_EPS 未満（列がほぼ同じ平面にある．特異，又は特異に近い）．
// 列の長さは二乗和のオーバーフロー／アンダーフローを避けて計算する (VectorNorm3())．
// せん断を含む行列（直交行列とスケールに分解できない行列）では近似の成分になる（true を返す）．
template <typename T> bool   AffineTrans<T>::computeComponents(void)
{
    if (_changed_components) {
        PRINT_MESG("AffineTrans<T>::computeComponents: ERROR: may destroy Components!\n");
    }
    if (std::numeric_limits<T>::is_integer) return false;
    if (_error || !_valid_matrix()) return false;

    T m[4][4];
    for (int i=0; i<4; i++) {
        for (int j=0; j<4; j++) m[i][j] = matrix.element(i+1, j+1);
    }
    if (!Matrix4Finite(m)) return false;
    if (m[3][0]!=(T)0.0 || m[3][1]!=(T)0.0 || m[3][2]!=(T)0.0 || m[3][3]!=(T)1.0) return false;

    // 列の長さ（スケール）．通常の値では従来と同じ sqrt(二乗和)
    T sx = (T)VectorNorm3(m[0][0], m[1][0], m[2][0]);
    T sy = (T)VectorNorm3(m[0][1], m[1][1], m[2][1]);
    T sz = (T)VectorNorm3(m[0][2], m[1][2], m[2][2]);
    if (!(sx>=(T)JBXL_EPS && sy>=(T)JBXL_EPS && sz>=(T)JBXL_EPS)) return false;
    if (!std::isfinite((double)sx) || !std::isfinite((double)sy) || !std::isfinite((double)sz)) return false;

    // 正規化した列の行列式．負なら鏡映，絶対値が JBXL_EPS 未満なら特異（に近い）
    T c[3][3];
    for (int i=0; i<3; i++) {
        c[i][0] = m[i][0]/sx;
        c[i][1] = m[i][1]/sy;
        c[i][2] = m[i][2]/sz;
    }
    T det = c[0][0]*(c[1][1]*c[2][2] - c[1][2]*c[2][1])
          - c[0][1]*(c[1][0]*c[2][2] - c[1][2]*c[2][0])
          + c[0][2]*(c[1][0]*c[2][1] - c[1][1]*c[2][0]);
    if (!(std::fabs(det)>=(T)JBXL_EPS)) return false;
    // 線形部分の行列式が負（鏡映）の場合は，x のスケールを負にする．残りが回転行列になり，computeMatrix() で元の行列に戻る．
    if (det<(T)0.0) sx = -sx;

    T r[3][3];
    for (int i=0; i<3; i++) {
        r[i][0] = m[i][0]/sx;
        r[i][1] = m[i][1]/sy;
        r[i][2] = m[i][2]/sz;
    }
    Quaternion<T> rot = RotMatrixElements2Quaternion<T>(r[0][0], r[0][1], r[0][2], r[1][0], r[1][1], r[1][2], r[2][0], r[2][1], r[2][2]);
    if (rot.c<(T)0.0) return false;

    // 検証に成功したので確定する
    scale.set(sx, sy, sz);
    rotate = rot;
    shift.set(m[0][3], m[1][3], m[2][3]);

    _changed_matrix     = false;
    _changed_components = false;
    _matrix_no_scale    = false;
    return true;
}


// 変換行列を用いて，ベクトルを変換する．ヒープを使わない．
// 結果の n は計算し直す．c と d は v の値を引き継ぐ（Matrix * Vector と同じ）．
// 行列に有限でない値がある場合は，結果も有限でない値になる（従来どおり．getLatestMatrix() の false で検出できる）．
template <typename T> Vector<T>  AffineTrans<T>::execMatrixTrans(Vector<T> v)
{
    // コンポーネントが変更されている場合と，行列がスケールなし (computeMatrix(false)) で作られている場合は，
    // スケールを含めて計算し直す．行列を直接設定した場合 (_changed_matrix) はその行列を使う．
    if (need_compute_matrix() || (_matrix_no_scale && !_changed_matrix)) computeMatrix(true);

    T m[4][4];
    getLatestMatrix(m);         // computeMatrix() で行列を確保できなかった場合は成分から作った行列

    T vv[4] = { v.x, v.y, v.z, (T)1.0 };
    T rv[3];
    for (int i=0; i<3; i++) {
        T st = (T)0;
        for (int k=0; k<4; k++) st = st + m[i][k]*vv[k];         // Matrix の operator * と同じ順序で計算する
        rv[i] = st;
    }

    return Vector<T>(rv[0], rv[1], rv[2], 0.0, v.c, v.d);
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

