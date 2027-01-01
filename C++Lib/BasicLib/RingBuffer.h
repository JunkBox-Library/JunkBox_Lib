#ifndef  __JBXL_CPP_RINGBUFFER_H_
#define  __JBXL_CPP_RINGBUFFER_H_

/**
@brief    固定サイズのデータを一定数だけ保持する汎用リングバッファ CRingBuffer のクラス定義
@file     RingBuffer.h
@author   Fumi.Iseki (C)
*/

#include "tools++.h"


namespace jbxl {


/// 固定長データのリングバッファ．満杯の時に追加すると，最も古いデータを上書きする．排他制御はしない．
class CRingBuffer
{
public:
    CRingBuffer(void) { init_data();}
    CRingBuffer(int rsz, int dsz) { init_data(); init(rsz, dsz);}
    virtual ~CRingBuffer(void)  { free();}

protected:
    void**  buf;

    int     bufsz;
    int     datasz;
    int     spoint;
    int     epoint;
    int     datano;

public:
    int     state;
    BOOL    enable;

protected:
    void    init_data(void);
    int     relativeIndex(int pos) const;

public:
    BOOL    init(int ring_size, int data_size);
    void    free(void);
    void    clear(void);

    void*   get(void);               ///< 最古の未読データを取り出す．空なら NULL．
    void*   get(int pos);            ///< 次の書き込み位置からの相対位置を参照する．
    void    put(void* ptr);          ///< 末尾に追加する．満杯なら最古のデータを上書きする．
    void    put(void* ptr, int pos); ///< 相対位置に書き込む．読み書き位置や件数は進めない．
};


}        // namespace


#endif
