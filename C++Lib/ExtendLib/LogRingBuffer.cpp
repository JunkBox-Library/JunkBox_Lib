/**
@brief    ログ表示用の行単位のリングバッファ CLogRingBuffer の実装
@file     LogRingBuffer.cpp
@author   Fumi.Iseki (C)

テキストデータは行に分け，バイナリデータは 16進表示の行に変換して格納する．排他制御は行わない．
*/

#include "LogRingBuffer.h"
#include <stdint.h>


using namespace jbxl;


CLogRingBuffer::~CLogRingBuffer(void)
{
    //DEBUG_INFO("INFO: DESTRUCTOR: CLogRingBuffer");

    if (pBuf!=NULL) del_Buffer_dim(&pBuf);
    if (kindData!=NULL) free(kindData);
    if (inputSrc!=NULL) free(inputSrc);
    kindData = inputSrc = NULL;
    maxBufSize = 0;

    //DEBUG_INFO("INFO: DESTRUCTOR: CLogRingBuffer");
}


int  CLogRingBuffer::init(int size)
{
    bool  err_flag = false;

    maxBufSize = tlDataSize = 0;
    maxLineX   = maxLineY   = 0;
    rPos = wPos = 0;
    indentSize = 7;     // 行番号部分 "00000| " の長さ（最小値）
    pBuf     = NULL;
    kindData = NULL;
    inputSrc = NULL;

    // 1回の書き込みで，データ行の後に目印行を 2行書くので，3行以上必要．
    if (size<3 || (size_t)size>SIZE_MAX/sizeof(Buffer)) return 1;

    pBuf     = (Buffer*)malloc(sizeof(Buffer)*size);
    kindData = (int*)malloc(sizeof(int)*size);
    inputSrc = (int*)malloc(sizeof(int)*size);

    if (pBuf!=NULL && inputSrc!=NULL && kindData!=NULL) {
        memset(pBuf,     0, sizeof(Buffer)*size);
        memset(kindData, 0, sizeof(int)*size);
        memset(inputSrc, 0, sizeof(int)*size);
        maxBufSize = size;

        for (int i=0; i<size; i++) {
            pBuf[i] = make_Buffer(LBUF);
            if (pBuf[i].buf==NULL) {
                err_flag = true;
                break;
            }
            pBuf[i].state = size;
        }
    }
    else {
        err_flag = true;
    }

    if (err_flag) {
        if (pBuf!=NULL) {
            if (maxBufSize>0) del_Buffer_dim(&pBuf);
            else              free(pBuf);
        }
        if (kindData!=NULL) free(kindData);
        if (inputSrc!=NULL) free(inputSrc);
        pBuf = NULL;
        kindData = inputSrc = NULL;
        maxBufSize = 0;             // 以後の操作は何もしない
        return 1;
    }
    return 0;
}


/// 全ての行を空にする．領域は解放しない．
void  CLogRingBuffer::clear()
{
    if (maxBufSize<=0 || pBuf==NULL) return;

    for (int i=0; i<maxBufSize; i++) {
        pBuf[i].buf[0] = '\0';
        pBuf[i].vldsz  = 0;
    }

    tlDataSize = 0;
    maxLineX = maxLineY = 0;
    rPos = wPos = 0;

    return;
}


/**
void  CLogRingBuffer::putRingBuffer(Buffer buf, int input, int kind)

バッファの最後にデータを追加する．

@param buf   追加するデータ．
@param input データのタグ LOG_RB_MESG, LOG_RB_INFO, LOG_RB_DEBUG, LOG_RB_WARN, LOG_RB_ERR
@param kind  データの種類 LOG_RB_UNKNOWN_DATA, LOG_RB_TEXT_DATA, LOG_RB_TEXT_HALF_DATA, LOG_RB_BINARY_DATA, LOG_RB_BINHEX_DATA
*/
void  CLogRingBuffer::putRingBuffer(Buffer buf, int input, int kind)
{
    int  i,  nxt = 0;
    bool recalcX = false;
    char num[10];

    if (maxBufSize<=0 || pBuf==NULL) return;
    if (buf.buf==NULL || buf.vldsz<=0) return;
    Buffer* dim = decompline_Buffer_dim(buf, ON);
    if (dim==NULL) return;
    if (dim->state<=0) {
        del_Buffer_dim(&dim);
        return;
    }
    tlDataSize += buf.vldsz;    

#ifdef DEBUG
    int total = 0;
    for (i=0; i<dim->state; i++) {
        total += dim[i].vldsz;
    }
    if (buf.vldsz!=total) {
        DEBUG_ERR("ERROR: CLogRingBuffer::putRingBuffer(): mismatch total data size!! %d %d", buf.vldsz, total);
    }
#endif
    
    // 前の行の続き
    int pos = wPos - 1;
    if (pos<0) pos += maxBufSize;
    if (kindData[pos]==LOG_RB_TEXT_HALF_DATA && isText_Buffer(dim[0]) 
            && inputSrc[pos]==input && input!=LOG_RB_INFO && kind==LOG_RB_UNKNOWN_DATA) {
        cat_Buffer(&dim[0], &pBuf[pos]);
        kindData[pos] = LOG_RB_TEXT_DATA;
        maxLineX = Max(maxLineX, getLengthX(pos));
        nxt = 1;    // 処理済
    }
    
    // 新しい行．
    pos = wPos - 1; 
    for (i=nxt; i<dim->state; i++) {
        pos++;      // == wPos
        if (pos>=maxBufSize) pos -= maxBufSize;
        if (!recalcX && maxLineY==maxBufSize && maxLineX==getLengthX(pos)) recalcX = true;

        snprintf(num, 10, "%05d| ", pos);
        copy_s2Buffer(num, &pBuf[pos]);
        if      (input==LOG_RB_ERROR)   cat_s2Buffer("ERROR: ", &pBuf[pos]);
        else if (input==LOG_RB_WARNING) cat_s2Buffer("WARN : ", &pBuf[pos]);
        else if (input==LOG_RB_DEBUG)   cat_s2Buffer("DEBUG: ", &pBuf[pos]);
        else if (input==LOG_RB_INFO)    cat_s2Buffer("INFO : ", &pBuf[pos]);
        //else                          cat_s2Buffer("        ", &pBuf[pos]);

        cat_Buffer(&dim[i], &pBuf[pos]);
        if (kind==LOG_RB_UNKNOWN_DATA) kindData[pos] = LOG_RB_TEXT_DATA;
        else                           kindData[pos] = kind;
        inputSrc[pos] = input;
        maxLineX = Max(maxLineX, getLengthX(pos));
    }

    // 最後のデータの再確認
    if (nxt<dim->state && kind==LOG_RB_UNKNOWN_DATA) {
        Buffer last = dim[dim->state-1];
        if (isText_Buffer(last)) {
            if (last.buf!=NULL && last.vldsz>0) {
                unsigned char end = last.buf[last.vldsz-1]; 
                if (end!=CHAR_CR && end!=CHAR_LF) kindData[pos] = LOG_RB_TEXT_HALF_DATA;
            }
        }
        else {
            kindData[pos] = LOG_RB_BINARY_DATA;
        }
    }

    pos++;
    if (pos>=maxBufSize) pos -= maxBufSize;
    wPos = pos;

    // 次のn行を目印行にする．
    Buffer spbuf = rept_Buffer(' ', 80);
    cat_s2Buffer("\n", &spbuf);
    for (i=0; i<2; i++) {
        copy_Buffer(&spbuf, &pBuf[pos]);
        inputSrc[pos] = LOG_RB_INFO;
        kindData[pos] = LOG_RB_TEXT_DATA;
        pos++;
        if (pos>=maxBufSize) pos -= maxBufSize;
    }
    free_Buffer(&spbuf);

    // コンテキストのサイズを計算
    if (maxLineY<maxBufSize) {
        if (wPos+1<maxLineY) maxLineY = maxBufSize;
        else  maxLineY = wPos + 1;
    }
    //DEBUG_WARN("WARNING: MaxY = %d", maxLineY);
    
    if (recalcX) {
        maxLineX = 0;
        for (i=0; i<maxBufSize; i++) {
            maxLineX = Max(maxLineX, getLengthX(i));
        }
    }

    del_Buffer_dim(&dim);
    return;
}


/**
void  CLogRingBuffer::rewriteBinHexRingBuffer(int n, int input)

バッファ位置 nにあるデータを 16進表示で書き直す．
主に，位置 nにあるデータがバイナリの場合に使用する．

@param  n      バッファの位置
@param  input  データの種類 (LOG_RB_*)
*/
void  CLogRingBuffer::rewriteBinHexRingBuffer(int n, int input)
{
    if (maxBufSize<=0 || pBuf==NULL) return;
    n = n%maxBufSize;
    if (n<0) n += maxBufSize;
    if (pBuf[n].buf==NULL) return;

    // 行頭の "行番号| " と，MESG 以外の場合の "ERROR: " などの種別を飛ばす．
    int indent = indentSize;
    for (int i=0; i<pBuf[n].vldsz-1; i++) {
        if (pBuf[n].buf[i]=='|' && pBuf[n].buf[i+1]==' ') {
            indent = i + 2;
            break;
        }
    }
    int src = inputSrc[n];
    if (src==LOG_RB_ERROR || src==LOG_RB_WARNING || src==LOG_RB_DEBUG || src==LOG_RB_INFO) indent += 7;
    if (indent>pBuf[n].vldsz) indent = pBuf[n].vldsz;

    Buffer dup = pBuf[n];
    dup.buf    = dup.buf   + indent;
    dup.vldsz  = dup.vldsz - indent;

    Buffer buf = dump_Buffer(dup);
    wPos = n;
    putRingBuffer(buf, input, LOG_RB_BINHEX_DATA);

    free_Buffer(&buf);
}


/**
void  CLogRingBuffer::putRingFormat(int input, char* fmt, ...)

可変数変数用の書き込み用関数．バッファの最後に生成された文字列を追加する．

@param  input  データの種類 (LOG_RB_*)
@param  fmt    printf() と同じ書式．NULL なら何もしない
*/
void  CLogRingBuffer::putRingFormat(int input, char* fmt, ...)
{
    if (fmt==NULL) return;

    va_list  args;
    va_start(args, fmt);
    putRingFormat(input, fmt, args);
    va_end(args);

    return;
}


/**
void  CLogRingBuffer::putRingFormat(int input, char* fmt, va_list args)

可変数変数用の書き込み用関数．バッファの最後に生成された文字列を追加する．
上位の関数から呼び出して使用する．

@param  input  データの種類 (LOG_RB_*)
@param  fmt    printf() と同じ書式．NULL なら何もしない
@param  args   書式に対応する引数
*/
void  CLogRingBuffer::putRingFormat(int input, char* fmt, va_list args)
{
    if (fmt==NULL) return;

    Buffer buf = make_Buffer(LBUF);
    if (buf.buf==NULL) return;
    vsnprintf((char*)buf.buf, LBUF-1, fmt, args);
    recalc_strlen_Buffer(&buf);

    putRingBuffer(buf, input, LOG_RB_TEXT_DATA);
    free_Buffer(&buf);
    
    return;
}


/**
Buffer  CLogRingBuffer::getRingBuffer(void)
    
バッファの先頭のデータを読み込む．データポインタを移動させる．

@return バッファの先頭のデータ
*/
Buffer  CLogRingBuffer::getRingBuffer(void)
{
    Buffer buf = init_Buffer();
    buf.state  = -1;
    if (maxBufSize<=0 || pBuf==NULL) return buf;

    buf = make_Buffer(LBUF);

    copy_Buffer(&pBuf[rPos], &buf);
    buf.state = inputSrc[rPos];

    rPos++;
    if (rPos>=maxBufSize) rPos -= maxBufSize;

    return buf;
}


/**
Buffer  CLogRingBuffer::getRingBuffer(int pos)

バッファの位置を指定して読み込む．データポインタの移動無し．

@param  pos  バッファの位置
@return 指定した位置のデータ
*/
Buffer  CLogRingBuffer::getRingBuffer(int pos)
{
    Buffer buf = init_Buffer();
    buf.state  = -1;

    if (pos<0 || maxBufSize<=0 || pBuf==NULL) return buf;
    if (pos>=maxBufSize) pos = pos%maxBufSize;

    buf = make_Buffer(LBUF);
    copy_Buffer(&pBuf[pos], &buf);
    buf.state = inputSrc[pos];

    return buf;
}

