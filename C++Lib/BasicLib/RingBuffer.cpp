/**
@brief    固定サイズのデータを一定数だけ保持する汎用リングバッファ CRingBuffer の実装
@file     RingBuffer.cpp
@author   Fumi.Iseki (C)

書き込み位置を基準に，過去のデータを相対位置で取り出すことができる．排他制御は行わない．
*/

#include  "RingBuffer.h"


using namespace jbxl;


void  CRingBuffer::init_data(void)
{
    buf     = NULL;
    bufsz   = 0;
    datasz  = 0;
    spoint  = 0;
    epoint  = 0;
    datano  = 0;
    state   = 0;
    enable  = FALSE;
}


/**
BOOL  CRingBuffer::init(int ring_size, int data_size)

リングバッファの領域を確保する．既にある領域は解放する．

@param  ring_size  データの最大数
@param  data_size  データ 1個の長さ（バイト）
@retval TRUE   成功
@retval FALSE  引数が不正，またはメモリ不足
*/
BOOL  CRingBuffer::init(int ring_size, int data_size)
{
    if (ring_size<=0 || data_size<=0) return FALSE;
    this->free();

    buf = (void**)malloc(ring_size*sizeof(void*));
    if (buf==NULL) return FALSE;
    memset(buf, 0, ring_size*sizeof(void*));
    bufsz  = ring_size;
    datasz = data_size;

    BOOL ret = TRUE;
    for (int i=0; i<bufsz; i++) {
        buf[i] = (void*)malloc(datasz);
        if (buf[i]==NULL) {
            this->free();
            ret = FALSE;
            state = -1;
            break;
        }
        memset(buf[i], 0, datasz);
    }

    if (ret) enable = TRUE;
    return ret;
}


/// リングバッファの領域を解放する．
void  CRingBuffer::free(void)
{
    if (!isNull(buf)) {
        for (int i=0; i<bufsz; i++) {
            if (!isNull(buf[i])) {
                ::free(buf[i]);
            }
        }
        ::free(buf);
    }    
    init_data();

    return;
}


/// データを全て 0 にし，未読データの数と位置を初期化する．領域は解放しない．
void  CRingBuffer::clear(void)
{
    for (int i=0; i<bufsz; i++) {
        memset(buf[i], 0, datasz);
    }
    spoint  = 0;
    epoint  = 0;
    datano  = 0;
    state   = 0;

    return;
}


void* CRingBuffer::get(void)
{
    void* ptr = NULL;

    if (datano>0) {
        ptr = buf[spoint];
        spoint++;
        if (spoint==bufsz) spoint = 0;
        datano--;
    }

    return ptr;
}


int CRingBuffer::relativeIndex(int pos) const
{
    int index = (int)(((long long)epoint + pos)%bufsz);
    return index<0 ? index + bufsz : index;
}


void* CRingBuffer::get(int pos)
{
    if (!enable) return NULL;
    return buf[relativeIndex(pos)];
}


void CRingBuffer::put(void* ptr)
{
    if (!enable || ptr==NULL) return;
    memcpy(buf[epoint], ptr, datasz);
    epoint++;
    if (epoint==bufsz) epoint = 0;
    if (datano<bufsz) datano++;
    else spoint = epoint;
}


void CRingBuffer::put(void* ptr, int pos)
{
    if (!enable || ptr==NULL) return;
    memcpy(buf[relativeIndex(pos)], ptr, datasz);
}
