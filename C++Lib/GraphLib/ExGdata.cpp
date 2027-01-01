/**
@brief    参照数によるメモリ管理機能を持つ共通画像ヘッダ ExCmnHead の実装（非推奨）
@file     ExGdata.cpp
@author   Fumi.Iseki
*/

#include  "ExGdata.h"

using namespace jbxl;


////////////////////////////////////////////////////////////////////////////////////////////////////////////
// ExCmnHead 
//

//
void  ExCmnHead::init(void)
{   
    init_CmnHead(this);
    dbyte = 0;
    state = 0;
    refno = NULL;
}


//
/**
境界 rb の大きさの画像領域を確保し，0 で初期化する．今の領域は開放しない．

@param  rb  境界．各方向の大きさは 最大値 - 最小値 + 1 になる
@param  d   色深度（bit）
@param  rn  参照数の変数．NULL の場合は今のものを使う
*/
void  ExCmnHead::set(RBound<int> rb, int d, int* rn) {
    set(rb.xmax-rb.xmin+1, rb.ymax-rb.ymin+1, rb.zmax-rb.zmin+1, d, rn);
    return;
}


//
/**
x*y*z の画像領域を確保し，0 で初期化する．今の領域は開放しない．

確保できない場合（大きさが unsigned int で表せない場合を含む）は grptr が NULL になり，state に JBXL_GRAPH_MEMORY_ERROR が入る．
@param  x   x方向のサイズ．0以下の場合は 1 とする
@param  y   y方向のサイズ．0以下の場合は 1 とする
@param  z   z方向のサイズ．0以下の場合は 1 とする
@param  d   色深度（bit）．0以下の場合は 8 とする
@param  rn  参照数の変数．NULL の場合は今のものを使う
*/
void  ExCmnHead::set(int x, int y, int z, int d, int* rn) 
{ 
    init_CmnHead(this);
    state = 0;
    getm(x, y, z, d); 

    if (rn!=NULL) setRefer(rn);
    else if (refno!=NULL) {
        if (grptr==NULL) *refno = -1;
        else             *refno =  1;
    }

    return;
}


//
/**
x*y*z のグラフィックデータ領域だけを確保し，0 で初期化する．今の領域は開放しない．

確保できない場合（大きさが unsigned int で表せない場合を含む）は grptr が NULL になり，state に JBXL_GRAPH_MEMORY_ERROR が入る．
@param  x  x方向のサイズ．0以下の場合は 1 とする
@param  y  y方向のサイズ．0以下の場合は 1 とする
@param  z  z方向のサイズ．0以下の場合は 1 とする
@param  d  色深度（bit）．0以下の場合は 8 とする
*/
void  ExCmnHead::getm(int x, int y, int z, int d)
{
    if (x<=0) x = 1;
    if (y<=0) y = 1;
    if (z<=0) z = 1;
    if (d<=0) d = 8;

    xsize = x;
    ysize = y;
    zsize = z;
    depth = d;
    state = 0;

    dbyte = d/8 + (d%8!=0);
    lsize = cmn_image_data_size(this);      // 桁あふれする場合は 0

    if (lsize>0) grptr = (uByte*)malloc(lsize*sizeof(uByte));
    else         grptr = NULL;
    if (grptr==NULL) {
        init_CmnHead(this);
        state = JBXL_GRAPH_MEMORY_ERROR;
        return;
    }
    memset(grptr, 0, lsize);
}


//
/**
参照数の変数を設定する．値は，画像があれば 1，無ければ -1 になる．

@param  rn  参照数の変数．所有権は移らない．NULL の場合はメモリ管理をしない
*/
void  ExCmnHead::setRefer(int* rn)
{
    refno = rn;
    if (refno!=NULL) {
        if (grptr==NULL) *refno = -1;
        else             *refno =  1;
    }
}


//
bool  ExCmnHead::isNull(void)
{
    if (grptr==NULL) return true;

#ifdef WIN32
    if (grptr==(uByte*)WIN_DD_NULL) return true;
#endif

    if (refno!=NULL) {
        if (*refno<0) return true;
        else          return false;
    }
    return false;
}


/**
void  ExCmnHead::mfree(bool azero)

グラフィックデータを開放する

メモリ管理をしている場合は，参照数を減らす．
メモリ管理をしていない場合は，何もしない．

@param  azero  true: 参照数が 0 になっても開放しない
*/
void  ExCmnHead::mfree(bool azero)
{
    if (refno!=NULL) {
        (*refno)--;
        if (!azero && *refno==0) {
            free_CmnHead(this);
            *refno = -1;
        }
        else if (*refno==-1) {
            DEBUG_MODE PRINT_MESG("ExCmnHead::free(): [警告] 通常ありえない参照数 0\n");
        }
        else if (*refno<-1) {
             *refno = -1;
        }
    }

    return;
}


/**
void  ExCmnHead::free(void)

グラフィックデータを開放する

メモリ管理をしている場合は，参照数を減らす．
メモリ管理をしていない場合は，強制的に開放する．
*/
void  ExCmnHead::free(void)
{
    if (refno==NULL) {
        if (!isNull()) {
            free_CmnHead(this);
        }
    }
    else {
        mfree();
    }
    return;
}


/**
void  ExCmnHead::ffree(void)

グラフィックデータを強制的に開放する
*/
void  ExCmnHead::ffree(void)
{  
    if (refno==NULL) {
        if (!isNull()) {
            free_CmnHead(this);
        }
    }
    else {
        if (*refno>=0) {
            free_CmnHead(this);
            *refno = -1;
        }
    }

    return;
}



///////////////////////////////////////////////////////////////////////////////////////////////////////////////
// ExCmnHead オペレータ
//

ExCmnHead  ExCmnHead::operator= (ExCmnHead& s)
{ 
    ExCmnHead dm = *this;
    
    kind  = s.kind;
    xsize = s.xsize;
    ysize = s.ysize;
    zsize = s.zsize;
    dbyte = s.dbyte;
    depth = s.depth;
    bsize = s.bsize;
    lsize = s.lsize;
    buf   = s.buf;
    grptr = s.grptr;
    state = s.state;

    if (!s.isNull()) {                          // コピー元はデータを持っている．
        if (s.refno!=NULL) {                        // コピー元は参照変数を持っている．
            if (*s.refno>=0) {                      // 相手の参照変数を使う．
                refno = s.refno;
                (*refno)++;
            }
            else {
                DEBUG_MODE PRINT_MESG("ExCmnHead::= (ExCmnHead): コピー元参照変数の不正!!\n");
            }
        }
        else {                                      // コピー元は参照変数を持っていない．
            if (refno!=NULL) {                          // 自分の参照変数を持っている．
                if (*refno<=-1) *refno = 1;             // 自分の参照変数が未使用ならそれを使う．
                else  refno = NULL;                         // 参照変数は誰かが使っているので，自分は参照変数無しになる．
            }   
        }
    }

    else {                                      // コピー元はデータを持っていない
        grptr = NULL;
        if (s.refno!=NULL) {                        // コピー元は参照変数を持っている．
            refno = s.refno;                            // 相手の参照変数を使う．
            *refno = -1;                                // データは無いので -1 に．
        }                                       
        else {                                      // コピー元は参照変数を持っていない．
            if (refno!=NULL) {                          // 自分の参照変数を持っている．
                if (*refno<=-1) *refno = -1;            // 自分の参照変数が未使用ならそれを使う．
                else refno = NULL;                          // 参照変数は誰かが使っているので，自分は参照変数無しになる．
            }
        }
    }

    if (!dm.isNull()) dm.free();
    return *this;
}


//
// 
ExCmnHead  ExCmnHead::operator= (CmnHead& s)
{ 
    if (!isNull()) free();

    kind  = s.kind;
    xsize = s.xsize;
    ysize = s.ysize;
    zsize = s.zsize;
    depth = s.depth;
    bsize = s.bsize;
    lsize = s.lsize;
    buf   = s.buf;
    grptr = s.grptr;
    state = 0;
    dbyte = (depth+7)/8;

    if (s.grptr!=NULL) {                        // コピー元はデータを持っている．
        if (refno!=NULL) {                          // 自分の参照変数を持っている．
            if (*refno<=-1) *refno =  1;            // 自分の参照変数が未使用ならそれを使う．
            else  refno = NULL;                         // 参照変数は誰かが使っているので，自分は参照変数無しになる．
        }   
    }

    else {                                      // コピー元はデータを持っていない
        grptr = NULL;
        if (refno!=NULL) {                          // 自分の参照変数を持っている．
            if (*refno<=-1) *refno = -1;            // 自分の参照変数が未使用ならそれを使う．
            else refno = NULL;                          // 参照変数は誰かが使っているので，自分は参照変数無しになる．
        }
    }

    return *this;
}

