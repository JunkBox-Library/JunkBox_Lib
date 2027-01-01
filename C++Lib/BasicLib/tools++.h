#ifndef  __JBXL_CPP_TOOLSPP_H_
#define  __JBXL_CPP_TOOLSPP_H_

/**
@brief    C++ 用の汎用クラス (パラメータ配列 ArrayParam，Base64，安全なファイル出力 SafeOutputFile) と，tList にオブジェクトを格納するテンプレート
@file     tools++.h
@author   Fumi.Iseki (C)
*/

#include "common++.h"
#include "tools.h"
#include "xtools.h"


//
namespace jbxl {


/////////////////////////////////////////////////////////////////////////////////////////////
// Classes
//


/**
 * 汎用配列パラメータ

 T は算術型またはポインタに限る (_value は malloc で確保し，要素のコンストラクタは呼ばない)．@n
 ArrayParam 自体の配列は new[] で確保し，freeArrayParams() で解放する．
*/
//template <typename T=double> class ArrayParam
template <typename T> class ArrayParam
{
private:
    int _size;
    T*  _value;

public:
    ArrayParam(int n = 0)     { init(n);}
    virtual ~ArrayParam(void) {}    // ディストラクタではなく，free() で解放する．

    void  init(int n = 0);
    void  free(void);
    void  free_ptr(void);           // _value[i] がポインタの場合，各ポイント先を開放

    int   get_size(void) { return _size;}
    const T* get_ptr(void) const { return _value;}  ///< 内部バッファ (共有の確認用．解放しないこと)
    T     get_value(int n);
    bool  set_value(int n, T val);

    bool  dup(ArrayParam<T> a, bool del = true);
};


/// n 個の要素の領域を確保し，0 で初期化する．既に持っている領域は解放しない．確保できない場合は空になる．
template <typename T> void  ArrayParam<T>::init(int n)
{
    if (n<0) n = 0;
    _size = n;
    if (_size==0) {
        _value = NULL;
        return;
    }
    _value = (T*)malloc(sizeof(T)*_size);
    if (_value==NULL) _size = 0;            // 確保できない場合は空にする
    for (int i=0; i<_size; i++) _value[i] = (T)0;   // 0 (ポインタは NULL) で初期化．free_ptr() が未設定の要素を解放しないように

    return;
}


/// 領域を解放する．要素がポインタの場合，その先は解放しない（先に free_ptr() を呼ぶ）．
template <typename T> void  ArrayParam<T>::free(void)
{
    if (_size>0) {
        _size = 0;
        //DEBUG_MODE PRINT_MESG("ArrayParam<T>::free: _value = %016x\n", _value);
        if (_value!=NULL) ::free(_value);
    }
    _value = NULL;
    return;
}


/**
_value[i] がポインタの場合．（実行注意！）@n
_value 自体は freeしない．
*/
template <typename T> void  ArrayParam<T>::free_ptr(void)
{
    if (_size<=0 || _value==NULL) return;

    for (int i=0; i<_size; i++) {
        if (_value[i]!=NULL){
            ::free(_value[i]);
            _value[i] = NULL;
        }
    }
    return;
}


/// n 番目の要素を返す．n が範囲外の場合は，警告を表示して端の要素を返す．空の場合は 0．
template <typename T> T  ArrayParam<T>::get_value(int n)
{
    if (n>=_size || n<0) {
        PRINT_MESG("WARNING: ArrayParam<T>::get_value: size missmatch (%d !< %d)\n", n, _size);
    }
    if (_size<=0 || _value==NULL) return (T)0;

    if (n<0) n = 0;
    else if (n>=_size) n = _size - 1;

    return _value[n];
}


/**
n 番目の要素に val を設定する．n が範囲外の場合は，警告を表示して false を返す．
*/
template <typename T> bool  ArrayParam<T>::set_value(int n, T val)
{
    if (_size<=0 || _value==NULL) return false;

    if (n>=_size || n<0) {
        PRINT_MESG("WARNING: ArrayParam<T>::set_value: size missmatch (%d !< %d)\n", n, _size);
        return false;
    }

    _value[n] = val;

    return true;
}


/**
<code>template &lt;typename T&gt; bool ArrayParam&lt;T&gt;::dup(ArrayParam&lt;T&gt; a, bool del)</code>

ArrayParam<T> のコピーを作る．@n
新しい領域へのコピーが成功してから，del が true の場合は古い領域を解放する．
古い領域が a と同じバッファ (浅いコピー) の場合は，a が使い続けるので解放しない．@n
コピーに失敗した場合は何も変更しない．

@param  a      コピー元のデータ．
@param  del    古いデータを解放するか？　true: 解放する（デフォルト），false: 解放しない．@n
               true はこのオブジェクトが古いデータを単独で所有していることを呼び出し側が保証する場合に使う
               (ArrayParam は値渡しで浅いコピーされるので，他のコピーが同じデータを参照していると無効になる)．
               所有を確認できない場合は false にすること．
@retval true   成功．
@retval false  メモリを確保できなかった．
*/
template <typename T> bool ArrayParam<T>::dup(ArrayParam<T> a, bool del)
{
    int  num = (a._size>0 && a._value!=NULL) ? a._size : 0;
    T*   val = NULL;
    if (num>0) {
        val = (T*)malloc(sizeof(T)*num);
        if (val==NULL) return false;
        for (int i=0; i<num; i++) val[i] = a._value[i];
    }

    if (del && this->_size>0 && this->_value!=NULL && this->_value!=a._value) ::free(this->_value);
    this->_value = val;
    this->_size  = num;
    return true;
}


/**
void  freeArrayParams(ArrayParam<T>* p, int num)

new[] で確保した ArrayParam の配列 (要素数 num) を，各要素の free() の後に delete[] で解放する．@n
この関数呼び出し後に，必ず p = NULL とすること．

@param  p    解放する配列．NULL なら何もしない
@param  num  配列の要素数
*/
template <typename T> void  freeArrayParams(ArrayParam<T>* p, int num)
{
    if (p!=NULL) {
        for (int i=0; i<num; i++) {
            p[i].free();
        }
        delete[] p;
    }
}


/**
 * Class Base64
 *
 *unsigned char* を返す encode(), decode() は ::free() が必要
 */
class Base64
{
public:
    Base64(void) { init();}
    virtual ~Base64(void)  { free();}

private:
    void    init(void) { }
    void    free(void) { }

protected:

public:
    unsigned char* encode(unsigned char* str, int  sz) { return encode_base64(str, sz);}   ///< sz バイトのデータを Base64 の文字列にする．要 ::free()
    unsigned char* decode(unsigned char* str, int* sz) { return decode_base64(str, sz);}   ///< Base64 の文字列をデータに戻す．長さは sz に入る．要 ::free()
    Buffer         encode(Buffer buf) { return encode_base64_Buffer(buf);}   ///< Buffer のデータを Base64 の文字列にする．要 free_Buffer()
    Buffer         decode(Buffer buf) { return decode_base64_Buffer(buf);}   ///< Base64 の文字列をデータに戻す．要 free_Buffer()

    Buffer         encode_Buffer_bin(unsigned char* str, int  sz, int nopad=FALSE) { return encode_base64_Buffer_bin(str, sz, nopad);}   ///< sz バイトのデータを Base64 の文字列にする．nopad が TRUE なら末尾の = を付けない．要 free_Buffer()
};



/////////////////////////////////////////////////////////////////////////////////////////////
//
//

/**
非推奨
use  get_local_timestamp(time(0), "%Y-%m-%dT%H:%M:%SZ"));   need free()

inline  char*  GetLocalTime(char deli1='-', char deli2='T', char deli3=':', char deli4='Z')        ///< not free()
{
    return get_localtime(deli1, deli2, deli3, deli4);
}
*/



/////////////////////////////////////////////////////////////////////////////////////////////
// by tList
//

/**
<code>template &lt;typename T&gt; tList* add_tList_object(tList* lt, T obj)</code>

obj を new したオブジェクトに代入（T の代入演算子でコピー）し，そのポインタを持つノードを lt の後に追加する．@n
このリストは del_tList() ではなく，必ず del_tList_object<T>() で解放すること．

@param  lt   追加する位置のノード．NULL の場合は新しいリストになる
@param  obj  追加するオブジェクト
@return 追加したノードへのポインタ．失敗した場合は NULL
*/
template <typename T> tList* add_tList_object(tList* lt, T obj)
{
    tList* pt = add_tList_node_bystr(lt, 0, 0, NULL, NULL, NULL, 0);
    if (pt==NULL) return NULL;

    T* pp = new T();
    *pp = obj;
    pt->ldat.ptr = (void*)pp;           // new したオブジェクトを複製せずにそのまま持つ
    pt->ldat.sz  = (int)sizeof(T);

    return pt;
}


/**
add_tList_object() で作ったリストを，各ノードのオブジェクト（T 型．free() を呼ぶ）を含めて全て削除する．

@param[in,out] lp  リストの先頭へのポインタのアドレス．NULL は不可
*/
template <typename T> void   del_tList_object(tList** lp)
{
    tList* lt = *lp;

    while(lt!=NULL) {
        T* pp = (T*)lt->ldat.ptr;
        if (pp!=NULL) {
            pp->free();
            delete(pp);
        }
        lt->ldat.ptr = NULL;
        lt->ldat.sz  = 0;
        lt = lt->next;
    }
    del_tList(lp);
}



/////////////////////////////////////////////////////////////////////////////////////////////
// 出力ファイルの安全な作成と確定
//

/**
class  SafeOutputFile

出力ファイルを作成して，書き込みがすべて成功した場合だけ確定する．FBXData::outputFile() と同じ方式を，他の出力形式
(DAE，OBJ/MTL，glTF/BIN，GLB，STL) でも使えるようにしたもの．

<ul>
<li>新規の場合も既存のファイルを置き換える場合も，同じディレクトリに排他的に作成した一時ファイル (O_CREAT|O_EXCL) に書き，
  close() で fflush()，ferror()，fclose() を確認し，commit() で出力するファイルに確定する．失敗又は破棄した場合は自分の一時ファイル
  だけを削除する．出力先のパスは削除しないので，他の出力が確定したファイルを消すことはない．</li>
<li>置き換え: 既存の通常のファイルとシンボリックリンク (リンク自体．リンク先には書き込まない．POSIX では lstat()) だけを置き換える
  (POSIX は rename()，Windows は MoveFileExA(MOVEFILE_REPLACE_EXISTING))．ディレクトリ，FIFO，ソケット，デバイス等と，
  書き込みが許可されていないファイル (Windows では読み取り専用の属性) は置き換えずに open() が失敗する．確定の直前にも種類を調べる．</li>
<li>新規: open() の後に他の出力が同じパスに確定した場合は，置き換えずに commit() が失敗する (競合．POSIX は link()，Windows は
  置き換えない MoveFileExA())．</li>
<li>許可属性 (POSIX): 新規 (とシンボリックリンクの置き換え) は 0666 で作成するので，従来の fopen(path, "w") と同じく umask に従う．
  既存の通常のファイルの置き換えは 0600 で作成して書き，close() でそのファイルの下位 9 ビットにする．umask は変更しない．
  所有者，ACL，setuid 等の上位のビット，ハードリンクは引き継がない（置き換えると別のファイルになる）．</li>
<li>置き換えにはディレクトリへの書き込みの許可が必要 (読み取り専用のディレクトリの中の既存のファイルは置き換えられない)．</li>
<li>ディレクトリの区切りは POSIX では '/' だけ，Windows では '/'，'\\'，':'．</li>
</ul>

使い方: open() → (fp に書き込む) → close() → commit()．複数のファイルを一組で出力する場合は，すべての close() が成功してから
それぞれの commit() を呼ぶ (commit() の途中で失敗した場合，先に確定したファイルは元に戻らない)．commit() しないで破棄する
（デストラクタ又は discard()）と，一時ファイルを削除する．外部から受け取った FILE* は扱わない．
*/
class  SafeOutputFile
{
public:
    SafeOutputFile(void) : fp(NULL), path(NULL), tmp_path(NULL), keep_mode(-1), replace(false), closed(false), committed(false) {}
    virtual ~SafeOutputFile(void) { discard();}

    FILE*  open(const char* fname, bool text=false);    ///< 書き込み用に開く．失敗した場合は NULL
    bool   close(void);                                 ///< fflush()，ferror()，(許可属性の設定)，fclose() を確認して閉じる．確定はしない
    bool   commit(void);                                ///< close() が成功したファイルを確定する（置き換える）
    void   discard(void);                               ///< 確定していない一時ファイルを削除する（出力先のパスは削除しない）

    FILE*  get_fp(void)   { return fp;}   ///< 書き込み中の FILE*．開いていなければ NULL．自分で fclose() しないこと
    const char* get_path(void) { return (path!=NULL) ? path : "";}   ///< 出力するファイルの名前．無ければ空文字列．禁 free
    bool   is_replace(void) { return replace;}         ///< open() の時に既存のファイル（又はシンボリックリンク）があったか

private:
    FILE*  fp;
    char*  path;            ///< 出力するファイル
    char*  tmp_path;        ///< 書き込んでいる一時ファイル (確定するまで)
    int    keep_mode;       ///< 置き換える既存の通常のファイルの許可属性 (下位 9 ビット)．-1 なら設定しない
    bool   replace;         ///< open() の時に既存のファイル（又はシンボリックリンク）があった
    bool   closed;          ///< close() が成功した
    bool   committed;       ///< commit() が成功した

    SafeOutputFile(const SafeOutputFile&);              ///< 複製しない
    SafeOutputFile& operator=(const SafeOutputFile&);
};


#ifdef JBXL_SAFE_OUTPUT_TEST_HOOKS
/// 試験用の失敗の注入．0 以外の場合，n 回目 (1から数える) の SafeOutputFile の open()/close()/commit() を失敗させる．
/// 回数は safe_output_test_count に数える (試験が 0 に戻す)．
extern int  safe_output_test_fail_open;
extern int  safe_output_test_fail_close;
extern int  safe_output_test_fail_commit;
extern int  safe_output_test_count_open;
extern int  safe_output_test_count_close;
extern int  safe_output_test_count_commit;
/// 試験用: NULL でない場合，commit() の中で出力先の種類を調べた後，確定する前に呼ぶ (その間の競合を作る)
extern void (*safe_output_test_before_commit)(const char* path);
/// 試験用: 0 以外の場合，新規の確定の link() をこの errno で失敗させる (link() が使えないファイルシステムの模擬)
extern int  safe_output_test_link_errno;
/// 試験用: 0 以外の場合，置き換えない rename (renameat2) をこの errno で失敗させる (対応しない環境の模擬)
extern int  safe_output_test_rename2_errno;
#endif



}        // namespace


#endif
