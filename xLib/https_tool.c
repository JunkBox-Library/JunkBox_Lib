/** 
@brief   SSL/TLS 接続を使った HTTP (HTTPS) のヘッダと本文の送受信
@file
@author  Fumi.Iseki (C)

http_tool の各関数に対応する HTTPS 用の関数で，接続済みの SSL を引数に取る．ENABLE_SSL が定義されている場合だけ有効になる．
*/

#ifdef CPLUSPLUS
    #undef CPLUSPLUS
#endif


#include "https_tool.h"


#ifdef ENABLE_SSL

#include "http_file_internal.h"

/**
int  send_https_header(int sofd, SSL* ssl, tList* pp, int mode)

ヘッダリストの内容を HTTPS通信で送信する．
ヘッダ中の Content-Length の値は操作しない．

@param  sofd    接続相手へのソケット
@param  ssl     接続相手への SSLソケット．SSL通信でない場合は NULL を指定．
@param  pp      送信するヘッダが格納されるリストへのポインタ．
@param  mode    @b ON:  ヘッダリスト内にコンテンツの一部があればそれも送信する．
@n              @b OFF: ヘッダリスト内にコンテンツの一部があっても送信しない．

@retval 0以上  mode==OFF: 送信した全データバイト数．
               mode==ON : 送信したコンテンツのバイト数．
@retval 0未満  エラー
@retval JBXL_ARGS_ERROR  リストへのポインタが NULL
*/
int  send_https_header(int sofd, SSL* ssl, tList* pp, int mode)
{
    int    hs=0, sz=0;
    Buffer buf;

    if (pp==NULL) return JBXL_ARGS_ERROR;

    buf = restore_protocol_header(pp, (char*)": ", mode, &hs);
    if (buf.buf==NULL) return JBXL_MALLOC_ERROR;
    if (buf.vldsz>0) {
        sz  = ssl_tcp_send_Buffer(sofd, ssl, &buf);
        if (sz>=0) {
            if (sz<hs) sz = JBXL_NET_SEND_ERROR;        // ヘッダの途中までしか送信できなかった
            else if (mode==ON) sz = sz - hs;
        }
    }

    free_Buffer(&buf);
    return sz;
}


/**
int  send_https_Buffer(int sofd, SSL* ssl, tList* pl, Buffer* buf)

ヘッダとバッファの内容を HTTP通信で送信する．

@param  sofd   接続相手へのソケット
@param  ssl    接続相手への SSLソケット．SSL通信でない場合は NULL を指定．
@param  pl     ファイルに先立って送信されるヘッダが格納されるリストへのポインタ．
@param  buf    送信するコンテンツが格納された Buffer変数へのポインタ．

@retval 0以上 送信したデータの全サイズ(Byte)
@retval JBXL_ARGS_ERROR  リストへのポインタが NULL
*/
int  send_https_Buffer(int sofd, SSL* ssl, tList* pl, Buffer* buf)
{
    int sz;
    Buffer snd;
 /*
    int nobody = FALSE;

    if (pl==NULL) return JBXL_ARGS_ERROR;
    if (buf==NULL || buf->vldsz<0 || buf->buf==NULL) nobody = TRUE;

    if (!nobody) {
        // Content-Length の書き換え
        tList* pp = pl;
        while(pp!=NULL) {
            if (!strcasecmp((const char*)(pp->ldat.key.buf), "Content-Length")) {
                copy_i2Buffer(buf->vldsz, &(pp->ldat.val));
                break;
            }
            pp = pp->next;
        }
    }

    snd = restore_protocol_header(pl, (char*)": ", OFF, NULL);
    if (!nobody) cat_Buffer(buf, &snd);
*/
    snd = rebuild_http_Buffer(pl, buf);
    sz  = ssl_tcp_send_Buffer(sofd, ssl, &snd);
    free_Buffer(&snd);

    return sz;
}


static int  send_https_bytes(int sofd, SSL* ssl, const unsigned char* data, int size)
{
    int sent = 0;
    while (sent<size) {
        int count = ssl_tcp_send(sofd, ssl, (char*)data+sent, size-sent);
        if (count<=0) return count<0 ? count : JBXL_SSL_SEND_ERROR;
        sent += count;
    }
    return sent;
}


/**
int  send_https_file(int sofd, SSL* ssl, tList* pl, const char* fname)

ヘッダとファイルの内容を HTTPS通信で送信する．

@param  sofd   接続相手へのソケット
@param  ssl    接続相手への SSLソケット．SSL通信でない場合は NULL を指定．
@param  pl     ファイルに先立って送信されるヘッダが格納されるリストへのポインタ．
@param  fname  送信するファイル名．ヘッダのみ送る場合は NULL

@retval 0以上 送信したデータの全サイズ(Byte)
@retval 0未満 エラー
*/
int  send_https_file(int sofd, SSL* ssl, tList* pl, const char* fname)
{
    if (ssl==NULL) return send_http_file(sofd, pl, fname);

    Buffer header = init_Buffer();
    Buffer body = init_Buffer();

    int ret = prepare_http_file_message(pl, fname, &header, &body);
    if (ret>=0) ret = send_https_bytes(sofd, ssl, header.buf, header.vldsz);
    if (ret>=0) {
        int sent = send_https_bytes(sofd, ssl, body.buf, body.vldsz);
        ret = sent<0 ? sent : ret+sent;
    }

    free_Buffer(&header);
    free_Buffer(&body);
    return ret;
}


/// read_http_header() に渡す受信関数．context は SSL*．ssl_tcp_recv_Buffer_wait() で 1回分のデータを受信する．
static int https_header_read(int sofd, void* context, Buffer* buf, int tm)
{
    return ssl_tcp_recv_Buffer_wait(sofd, (SSL*)context, buf, tm);
}


/**
int  recv_https_header(int sofd, SSL* ssl, tList** pl, int* len, int tm, FILE* fp, int* state)

HTTPS通信のヘッダ部分を受信して，リストに格納する．@n
NULLでない fp が指定された場合，受信した全てのデータをファイルに保存する．
受信したデータが HTTPSでない場合は，*pl の HDLIST_CONTENTS_KEY の値として受信データを格納する．

@param       sofd   接続相手へのソケット
@param       ssl    接続相手への SSLソケット．SSL通信でない場合は NULLを指定．
@param[out]  *pl    ヘッダ情報が格納されるリストへのポインタ．NULLなら格納しない．
                    (*pl)->ldat.id に HTTPデータのコマンド種別が入る．(HTTP_GET_METHOD など)
@param[out]  len    ヘッダ中の "Content-Length" の値（正の値）. 
                    "Content-Length" が存在しなければ @b HTTP_HEADER_UNKNOWN_LEN (0未満)．
                    チャンク形式なら @b HTTP_HEADER_CHUNKED (0未満)．
                    引き続く1回のセッション内でボディを転送するのなら，@b HTTP_HEADER_CLOSED_SESSION (0未満)．
                    受信データが HTTP でないなら @b HTTP_HEADER_NOT_HTTP (0未満)．
@param       tm     タイムアウト秒数．
@param       fp     受信した全てのデータを保存するためのファイルポインタ．NULLの場合は保存しない．
@param[out]  state  サーバとの接続状態．接続中なら TRUE．切断した場合は FALSE．NULLを指定しても良い．

@retval 0以上  受信した全バイト数
@retval 0      正常切断
@retval JBXL_SSL_RECV_ERROR  受信エラー
@retval JBXL_FILE_WRITE_ERROR fp への書込みに失敗した．*pl は NULL になる
@retval JBXL_ARGS_ERROR      無効な sofdを指定した または len にNULL を指定した

@attention fp は呼出し側のもので，この関数は閉じない．fp にはバッファがあるので，この関数が成功しても，ディスクへの書込みが
           成功したとは限らない．呼出し側で fflush() 又は fclose() の戻り値を調べること．書込みに失敗した場合，fp には
           途中までのデータが残る．
*/
int  recv_https_header(int sofd, SSL* ssl, tList** pl, int* len, int tm, FILE* fp, int* state)
{
    return read_http_header(sofd, ssl, https_header_read, pl, len, tm, fp, state, JBXL_SSL_RECV_ERROR);
}


/**
int  recv_https_content(int sofd, SSL* ssl, Buffer* buf, int len, int tm, FILE* fp, int* state)

HTTPSメッセージで recv_https_header() で受信したヘッダに引き続いて，コンテンツを受信する．

fp がNULLでなければ，受信データ（コンテンツ）はファイルにも保存される．

@param          sofd   接続相手へのソケット
@param          ssl    接続相手への SSLソケット．SSL通信でない場合は NULL を指定．
@param[in,out]  buf    全コンテンツを保存する変数．最初に，recv_https_header()で受信したコンテンツ部分を入れて置く．
@param          len    受信したヘッダの "Content-Length" の値．受信データのサイズのチェックに使用する．
@param          tm     タイムアウト秒数．
@param          fp     受信したコンテンツを保存するファイルディスクリプタ．NULLなら保存しない．
@param[out]     state  サーバとの接続状態．接続中なら TRUE．切断した場合は FALSE．NULLを指定しても良い．

@retval 0以上   全コンテンツのサイズ(Byte)．recv_https_header()で受信したコンテンツ部分を含む．
@retval 0未満   エラー．JBXL_ARGS_ERROR: bufが NULL，JBXL_MALLOC_ERROR: メモリ不足．
                JBXL_FILE_WRITE_ERROR: fp への書込みに失敗した（以降の通信は続けられない．buf には，それまでに受信したデータが入っている）．
                メモリ不足と書込みの失敗の場合は，通信を続けられないので，*stateを FALSE にする．

@attention fp は呼出し側のもので，この関数は閉じない．fp にはバッファがあるので，この関数が成功しても，ディスクへの書込みが
           成功したとは限らない．呼出し側で fflush() 又は fclose() の戻り値を調べること．書込みに失敗した場合，fp には
           途中までのデータが残る．
*/
int  recv_https_content(int sofd, SSL* ssl, Buffer* buf, int len, int tm, FILE* fp, int* state)
{
    int cc, sz;
    Buffer rcv;

    if (state!=NULL) *state = TRUE;
    if (buf==NULL) {
        if (state!=NULL) *state = FALSE;
        return JBXL_ARGS_ERROR;
    }
    sz = buf->vldsz>0 ? buf->vldsz : 0;
    if (write_http_file(buf->buf, sz, fp)<0) {
        if (state!=NULL) *state = FALSE;
        return JBXL_FILE_WRITE_ERROR;
    }

    // コンテンツの残りを受信
    rcv = make_Buffer(RECVBUFSZ);
    if (rcv.buf==NULL) {
        if (state!=NULL) *state = FALSE;
        return JBXL_MALLOC_ERROR;
    }
    while(sz<len) {
        //
        cc = ssl_tcp_recv_Buffer_wait(sofd, ssl, &rcv, tm);
        if (cc>0) {
            if (cat_Buffer(&rcv, buf)<0) {
                if (state!=NULL) *state = FALSE;
                sz = JBXL_MALLOC_ERROR;
                break;
            }
            if (write_http_file(rcv.buf, cc, fp)<0) {
                if (state!=NULL) *state = FALSE;
                sz = JBXL_FILE_WRITE_ERROR;
                break;
            }
            sz += cc;
        }
        else {
            if (state!=NULL) *state = FALSE;
            sz = cc;
            break;
        }
        //memset(rcv.buf, 0, cc);
    }

    free_Buffer(&rcv);
    return sz;
}


/// read_http_chunks() に渡す受信関数．context は SSL*．ssl_tcp_recv_Buffer_wait() で 1回分のデータを受信する．
static int https_chunk_read(int sofd, void* context, Buffer* buf, int tm)
{
    return ssl_tcp_recv_Buffer_wait(sofd, (SSL*)context, buf, tm);
}


/**
int  recv_https_chunked(int sofd, SSL* ssl, Buffer* buf, int tm, FILE* fp, int* state)

HTTPメッセージで recv_https_header() で受信したヘッダに引き続いて，Chunkモードのコンテンツデータを受信する．

fp がNULLでなければ，受信データ（コンテンツ）はファイルにも保存される．

@param          sofd   接続相手へのソケット
@param          ssl    接続相手への SSLソケット．SSL通信でない場合は NULL を指定．
@param[in,out]  buf    全コンテンツを保存する変数．最初に，recv_https_header()で受信したコンテンツ部分を入れて置く．
@param          tm     タイムアウト秒数．
@param          fp     受信したコンテンツを保存するファイルディスクリプタ．NULLなら保存しない．
@param[out]     state  サーバとの接続状態．接続中なら TRUE．切断した場合は FALSE．NULLを指定しても良い．

@retval 0以上   全コンテンツのサイズ(Byte)．recv_https_header()で受信したコンテンツ部分を含む．
@retval 0未満   エラー．JBXL_FILE_WRITE_ERROR: fp への書込みに失敗した（以降の通信は続けられない．buf には，それまでに受信したデータが入っている）．

@attention fp は呼出し側のもので，この関数は閉じない．fp にはバッファがあるので，この関数が成功しても，ディスクへの書込みが
           成功したとは限らない．呼出し側で fflush() 又は fclose() の戻り値を調べること．書込みに失敗した場合，fp には
           途中までのデータが残る．
*/
int  recv_https_chunked(int sofd, SSL* ssl, Buffer* buf, int tm, FILE* fp, int* state)
{
    return read_http_chunks(sofd, ssl, https_chunk_read, buf, tm, fp, state);
}


/**
int  recv_https_chunked_remain(int sofd, SSL* ssl, Buffer* buf, int chnksz, int tm)

chunk の残りのデータを読み込む．次の chunkのデータも読み込まれる可能性がある．

@param          sofd    接続相手へのソケット
@param          ssl     接続相手への SSLソケット．SSL通信でない場合は NULL を指定．
@param[in,out]  buf     残りのコンテンツを保存する変数．最初に，recv_http_header()で受信したコンテンツ部分を入れて置く．
@param          chnksz  最低限読み込むべきサイズ．chunkのサイズ
@param          tm      タイムアウト秒数．

@retval 1以上   読み込んだコンテンツのサイズ(Byte)．recv_http_header()で受信したコンテンツ部分を含む．
@retval 0以下   エラー．JBXL_ARGS_ERROR: bufが NULL，JBXL_MALLOC_ERROR: メモリ不足．
                既に chnksz 以上のデータがある場合も 0 を返す．
*/
int  recv_https_chunked_remain(int sofd, SSL* ssl, Buffer* buf, int chnksz, int tm)
{
    int cc = 0;
    if (buf==NULL) return JBXL_ARGS_ERROR;
    int sz = buf->vldsz>0 ? buf->vldsz : 0;
    if (chnksz<=sz) return 0;

    Buffer rcv = make_Buffer(RECVBUFSZ);
    if (rcv.buf==NULL) return JBXL_MALLOC_ERROR;

    while (chnksz>sz) {
        //memset(rcv.buf, 0, cc);
        cc = ssl_tcp_recv_Buffer_wait(sofd, ssl, &rcv, tm);
        if (cc<=0) {
            sz = cc;
            break;
        }
        if (cat_Buffer(&rcv, buf)<0) {
            sz = JBXL_MALLOC_ERROR;
            break;
        }
        sz += cc;
    }

    free_Buffer(&rcv);
    return sz;
}


/**
int  recv_https_closed(int sofd, SSL* ssl, Buffer* buf, int tm, FILE* fp)

HTTPSメッセージで recv_https_header() で受信したヘッダに引き続いて，長さ不明のコンテンツデータを受信する．
この命令で残りの全てのヘッダを読み込む．

fp がNULLでなければ，受信データ（コンテンツ）はファイルにも保存される．

@param          sofd   接続相手へのソケット
@param          ssl    接続相手への SSLソケット．SSL通信でない場合は NULL を指定．
@param[in,out]  buf    全コンテンツを保存する変数．最初に，recv_https_header()で受信したコンテンツ部分を入れて置く．
@param          tm     タイムアウト秒数．
@param          fp     受信したコンテンツを保存するファイルディスクリプタ．NULLなら保存しない．

@retval 0以上   全コンテンツのサイズ(Byte)．recv_https_header()で受信したコンテンツ部分を含む．
@retval JBXL_FILE_WRITE_ERROR   fp への書込みに失敗した．buf には，それまでに受信したデータが入っている．
@retval 0未満   エラー．JBXL_ARGS_ERROR: bufが NULL，JBXL_MALLOC_ERROR: メモリ不足，
                JBXL_NET_RECV_TIMEOUT: タイムアウト，JBXL_SSL_RECV_ERROR: SSL のエラー（致命的なアラート，接続のリセット等）．
                buf には，それまでに受信したデータが入っている．

SSL内部に復号済みのデータが残っている場合は，ソケットを待たずにそれを読む．

@attention fp は呼出し側のもので，この関数は閉じない．fp にはバッファがあるので，この関数が成功しても，ディスクへの書込みが
           成功したとは限らない．呼出し側で fflush() 又は fclose() の戻り値を調べること．書込みに失敗した場合，fp には
           途中までのデータが残る．
*/
int  recv_https_closed(int sofd, SSL* ssl, Buffer* buf, int tm, FILE* fp)
{
    int cc, sz, tout;
    Buffer rcv;

    if (buf==NULL) return JBXL_ARGS_ERROR;
    sz = buf->vldsz>0 ? buf->vldsz : 0;
    if (write_http_file(buf->buf, sz, fp)<0) return JBXL_FILE_WRITE_ERROR;      // ヘッダと一緒に受信した分

    rcv = make_Buffer(RECVBUFSZ);
    if (rcv.buf==NULL) return JBXL_MALLOC_ERROR;
    while ((tout=((ssl!=NULL && SSL_pending(ssl)>0) || recv_wait(sofd, tm)))) {
        cc = ssl_tcp_recv_Buffer_wait(sofd, ssl, &rcv, tm);
        if (cc>0) {
            if (cat_Buffer(&rcv, buf)<0) {
                free_Buffer(&rcv);
                return JBXL_MALLOC_ERROR;
            }
            if (write_http_file(rcv.buf, cc, fp)<0) {
                free_Buffer(&rcv);
                return JBXL_FILE_WRITE_ERROR;
            }
            sz += cc;
        }
        else {
            if (ssl!=NULL && cc<0) {                    // 切断ではない．途中までのデータを成功として返さない
                free_Buffer(&rcv);
                return cc;
            }
            break;
        }
        //memset(rcv.buf, 0, cc);
    }
    free_Buffer(&rcv);

    if (!tout) return JBXL_NET_RECV_TIMEOUT;

    return sz;
}


/**
int  recv_https_Buffer(int sofd, SSL* ssl, tList** pl, Buffer* buf, int tsecond, int* hdonly, int* state, int nochunk)

HTTPSメッセージを受信して，Buffer変数 *bufに保存する．gzipのエンコード処理は行わない．
bufのバッファ領域は予め確保されていること．

@param       sofd      接続相手へのソケット
@param       ssl       接続相手への SSLソケット．SSL通信でない場合は NULL を指定．
@param[out]  *pl       受信したヘッダが格納されるリストへのポインタ．必要ないなら NULLでも良い．
@param[out]  buf       コンテンツを格納する Buffer変数へのポインタ．バッファ部は予め確保して置く． 
@param       tsecond   最初の受信までのタイムアウト(s)
@param[out]  hdonly    データがヘッダのみの場合は TRUE, コンテンツもある場合は FALSE．NULLを指定しても良い．
@param[out]  state     サーバとの接続状態．接続中なら TRUE．切断した場合は FALSE．NULLを指定しても良い．
@param       nochunk   chunkデータを処理しない

@retval 0以上   受信したコンテンツのサイズ(Byte)
@retval JBXL_SSL_RECV_ERROR    受信エラー
@retval JBXL_ARGS_ERROR        buf エラー
@retval JBXL_NET_RECV_TIMEOUT  タイムアウトした．
@retval JBXL_MALLOC_ERROR      メモリ不足

HTTPでないデータを受信した場合は，そのデータを bufに入れて，そのサイズを返す．
*/
int  recv_https_Buffer(int sofd, SSL* ssl, tList** pl, Buffer* buf, int tsecond, int* hdonly, int* state, int nochunk)
{
    int    cc=0, hs, len;
    int    connect;
    Buffer cnt;
    tList* lp;
    
    if (buf==NULL || buf->buf==NULL) return JBXL_ARGS_ERROR;
    if (hdonly!=NULL) *hdonly = FALSE;

    clear_Buffer(buf);

    // ヘッダの受信
    hs = recv_https_header(sofd, ssl, &lp, &len, tsecond, NULL, &connect);
    if (state!=NULL) *state = connect;
    if (hs<=0) return hs;                                           // エラー
    if (len==0 || len==HTTP_HEADER_UNKNOWN_LEN) {                   // ヘッダのみ
        if (hdonly!=NULL) *hdonly = TRUE;
        if (pl!=NULL) *pl = lp;
        else del_tList(&lp);
        return hs;
    }

    // ヘッダ中に紛れ込んだコンテンツの取り出し
    cnt = search_protocol_header(lp, (char*)HDLIST_CONTENTS_KEY, 1);
    if (cnt.buf!=NULL) {
        cc = cnt.vldsz;
        hs = hs - cc;
        int ret = copy_Buffer(&cnt, buf);
        free_Buffer(&cnt);
        if (ret<0) {
            del_tList(&lp);
            if (state!=NULL) *state = FALSE;
            return JBXL_MALLOC_ERROR;
        }
    }

    if (lp!=NULL && lp->ldat.id==HTTP_UNKNOWN_METHOD) {             // not HTTP
        if (pl!=NULL) *pl = lp;
        else del_tList(&lp);
        return cc;
    }

    // コンテンツの受信
    if (connect) {
        if (len>0) {
            cc = recv_https_content(sofd, ssl, buf, len, tsecond, NULL, &connect);
        }
        else if (len==HTTP_HEADER_CHUNKED) {
            connect = HTTP_HEADER_CHUNKED;
            if (!nochunk) {
                cc = recv_https_chunked(sofd, ssl, buf, tsecond, NULL, &connect);
            }
        }
        else {  //if (len==HTTP_HEADER_CLOSED_SESSION) {
            cc = recv_https_closed(sofd, ssl, buf, tsecond, NULL);
            connect = FALSE;
        }
    }

    // for Chunked
    if (!nochunk && is_http_header_field(lp, (char*)"Transfer-Encoding", (char*)"chunked", 1)) {
        delete_protocol_header(&lp, (char*)"Transfer-Encoding", 0); 
        char* str = itostr_ts(cc);
        add_protocol_header(lp, (char*)"Content-Length", str);   
        freeNull(str);
    }

    if (pl!=NULL) *pl = lp;
    else del_tList(&lp);

    if (cc>0) cc = cc + hs;

    if (state!=NULL) *state = connect;
    return cc;
}


static int  recv_https_file_core(int sofd, SSL* ssl, tList** pl, const char* fname, FILE** pfp, const char* wdir, int tsecond, int* hdonly, int* state);


/**
int  recv_https_file(int sofd, SSL* ssl, tList** pl, const char* fname, const char* wdir, int tsecond, int* hdonly, int* state)

HTTPSメッセージを受信して，コンテンツをファイルに保存する．Encodingが gzipの場合は展開する．

@param       sofd      接続相手へのソケット
@param       ssl       接続相手への SSLソケット．SSL通信でない場合は NULL を指定．
@param[out]  *pl       受信したヘッダが格納されるリストへのポインタ．
@param       fname     保存するファイル名
@param       wdir      作業用ディレクトリを指定．NULLの場合は fname と同じディレクトリ（gzip の展開に使う）．
@param       tsecond   最初の受信までのタイムアウト(s)
@param[out]  hdonly    データがヘッダのみの場合は TRUE, コンテンツもある場合は FALSE．NULLを指定しても良い．
@param[out]  state     サーバとの接続状態．接続中なら TRUE．切断した場合は FALSE．NULLを指定しても良い．

@attention gzip の展開（gz_decode_file_replace()）は fname をパス名で開き直し，名前の変更で置き換える．
           wdir と fname のディレクトリには，第三者がファイルを作成・差し替えできないディレクトリ（共有の /tmp などではなく，
           自分だけが書き込めるディレクトリ）を指定すること．

@retval 1以上  受信したファイルのサイズ(Byte)（ヘッダを含む）
@retval 0      正常切断
@retval JBXL_SSL_RECV_ERROR    受信エラー
@retval JBXL_NET_RECV_TIMEOUT  タイムアウトした．
@retval JBXL_MALLOC_ERROR      メモリ不足
@retval JBXL_FILE_OPEN_ERROR   ファイル fname を作成できない．
@retval JBXL_FILE_WRITE_ERROR  ファイル fname への書き込みに失敗した．
@retval その他の負数           gzipの展開（gz_decode_file_replace()）に失敗した．

fname が NULLの場合，コンテンツは保存しない（受信して捨てる）．
エラーの場合も *pl には受信したヘッダが入っていることがある．
書き込みに失敗した場合，fname には途中までのデータが残ることがある（削除しない）．正しいファイルとして使わないこと．
*/
int  recv_https_file(int sofd, SSL* ssl, tList** pl, const char* fname, const char* wdir, int tsecond, int* hdonly, int* state)
{
    return recv_https_file_core(sofd, ssl, pl, fname, NULL, wdir, tsecond, hdonly, state);
}


/*
recv_https_file() と同じだが，コンテンツは fname を開き直さずに，既に開いているストリーム fp に書き込む．
fp は fname を書き込み用に開いたもの（create_temp_file() で排他作成したものなど）．
gzip の展開は fp を閉じた後に fname に対して行う．

fp はこの関数が引き取り，どの場合も（エラー，ヘッダのみの場合も）必ず fclose() する．
*/
static int  recv_https_file_fp(int sofd, SSL* ssl, tList** pl, const char* fname, FILE* fp, const char* wdir, int tsecond, int* hdonly, int* state)
{
    int cc = recv_https_file_core(sofd, ssl, pl, fname, &fp, wdir, tsecond, hdonly, state);
    if (fp!=NULL) fclose(fp);       // 書き込まずに終わった場合
    return cc;
}


/*
recv_https_file() の本体．
pfp が NULL でなく *pfp が NULL でなければ，コンテンツは fname を開き直さずに *pfp に書き込み，閉じて *pfp を NULL にする．
*/
static int  recv_https_file_core(int sofd, SSL* ssl, tList** pl, const char* fname, FILE** pfp, const char* wdir, int tsecond, int* hdonly, int* state)
{
    int    cc=0, hs, len;
    Buffer buf, cnt;
    FILE*  fp = NULL;
    int   connect;

    if (hdonly!=NULL) *hdonly = FALSE;

    // ヘッダの受信
    hs = recv_https_header(sofd, ssl, pl, &len, tsecond, NULL, &connect);
    if (state!=NULL) *state = connect;
    if (hs<=0) return hs;                                           // エラー
    if (len==0 || len==HTTP_HEADER_UNKNOWN_LEN) {                   // ヘッダのみ
        if (hdonly!=NULL) *hdonly = TRUE;
        return hs;
    }

    //PRINT_MESG("++ RECV HEADER ++++++++++\n");
    //print_tList(stderr, *pl);
    //PRINT_MESG("+++++++++++++++++++++++++\n");

    // ヘッダ中に紛れ込んだコンテンツの取り出し
    buf = make_Buffer(RECVBUFSZ);
    if (buf.buf==NULL) {
        if (state!=NULL) *state = FALSE;
        return JBXL_MALLOC_ERROR;
    }
    cnt = search_protocol_header(*pl, (char*)HDLIST_CONTENTS_KEY, 1);
    if (cnt.buf!=NULL) {
        /*DEBUG_MODE {
            if (len==HTTP_HEADER_CHUNKED) {
                char* line = get_line((char*)cnt.buf, 1);
                int chnksz = hexstr2i(line);
                PRINT_MESG("RECV_HTTPS_FILE: INFO: Chunk Size in Header = %d\n", chnksz);
                freeNull(line);
            }
        }*/
        cc = cnt.vldsz;
        hs = hs - cc;
        int ret = copy_Buffer(&cnt, &buf);
        free_Buffer(&cnt);
        if (ret<0) {
            free_Buffer(&buf);
            if (state!=NULL) *state = FALSE;
            return JBXL_MALLOC_ERROR;
        }
    }

    // コンテンツの受信
    if (connect) {
        if (len>0) {
            cc = recv_https_content(sofd, ssl, &buf, len, tsecond, NULL, &connect);
        }
        else if (len==HTTP_HEADER_CHUNKED) {
            cc = recv_https_chunked(sofd, ssl, &buf, tsecond, NULL, &connect);
            //PRINT_MESG("+++++++++ RECVSZ = %d\n", buf.vldsz);
        }
        else { //if (len==HTTP_HEADER_CLOSED_SESSION) {
            cc = recv_https_closed(sofd, ssl, &buf, tsecond, NULL);
            connect = FALSE;
        }
    }

    if (cc>0) {
        // コンテンツをファイルへ保存
        if (pfp!=NULL && *pfp!=NULL) {          // 開いているストリームに書き込む
            fp = *pfp;
            *pfp = NULL;
        }
        else if (fname!=NULL) {
            fp = fopen(fname, "wb");
            if (fp==NULL) {
                free_Buffer(&buf);
                if (state!=NULL) *state = connect;
                return JBXL_FILE_OPEN_ERROR;
            }
        }
        if (fp!=NULL) {
            int werr = (buf.vldsz>0 && fwrite(buf.buf, buf.vldsz, 1, fp)!=1);
            if (fclose(fp)!=0) werr = TRUE;     // gzip の展開（名前の変更）の前に閉じる
            fp = NULL;
            if (werr) {
                free_Buffer(&buf);
                if (state!=NULL) *state = connect;
                return JBXL_FILE_WRITE_ERROR;
            }
        }
        free_Buffer(&buf);

        //
        if (fname!=NULL) {
            buf = search_protocol_header(*pl, (char*)"Content-Encoding", 1);

            // Encoding 処理
            if (buf.buf!=NULL) {
                // gzip or deflate
                if (!strncasecmp((const char*)buf.buf, "gzip",    4) ||
                    !strncasecmp((const char*)buf.buf, "deflate", 7)) {
                    #ifdef DISABLE_ZLIB
                        DEBUG_MODE PRINT_MESG("RECV_HTTPS_FILE: WARNING: Content-Encoding is [%s]. But zlib is not installed!!\n", buf.buf);
                    #else
                        cc = gz_decode_file_replace(fname, wdir);
                        if (cc<0) {
                            free_Buffer(&buf);
                            if (state!=NULL) *state = connect;
                            return cc;
                        }
                        delete_protocol_header(pl, (char*)"Content-Encoding",  0);

                        // for chunked
                        if (is_http_header_field(*pl, (char*)"Transfer-Encoding", (char*)"chunked", 1)) {
                            delete_protocol_header(pl, (char*)"Transfer-Encoding", 0);  
                            char* str = itostr_ts(cc);
                            add_protocol_header(*pl, (char*)"Content-Length", str);  
                            freeNull(str);
                        }
                    #endif
                }

                else { 
                    DEBUG_MODE PRINT_MESG("RECV_HTTPS_FILE: WARNING: unknown Content-Encoding [%s]\n", buf.buf);
                }
                free_Buffer(&buf);
            }
            
            // No Encofing
            else {
                // for chunked
                if (is_http_header_field(*pl, (char*)"Transfer-Encoding", (char*)"chunked", 1)) {
                    delete_protocol_header(pl, (char*)"Transfer-Encoding", 0);  
                    char* str = itostr_ts(cc);
                    add_protocol_header(*pl, (char*)"Content-Length", str);  
                    freeNull(str);
                }
            }
        }
        cc = cc + hs;
    }
    else free_Buffer(&buf);

    if (state!=NULL) *state = connect;
    return cc;
}


/**
int   save_https_xml(int cofd, SSL* ssl, tList** pl, tXML** xml, char** recvfn, const char* wdir, int timeout, int* state)

受信した XML通信データをファイルに保存

@param       cofd      接続相手へのソケット
@param       ssl       接続相手への SSLソケット．SSL通信でない場合は NULL を指定．
@param[out]  *pl       受信したヘッダが格納されるリストへのポインタ．
@param[out]  *xml      パースされたデータが格納されるXML構造体へのポインタ 
@param[out]  *recvfn   保存するファイル名
@param       wdir      作業用ディレクトリを指定する．NULLの場合はカレントディレクトリ．
@param       timeout   最初の受信までのタイムアウト(s)
@param[out]  state     サーバとの接続状態．接続中なら TRUE．切断した場合は FALSE．NULLを指定しても良い．

@attention 作業ファイルは排他作成したストリームに直接書き込むが，gzip の展開と XML の読み込み（xml_parse_file()）は
           後でパス名を使って行う．wdir には第三者がファイルを作成・差し替えできないディレクトリ（共有の /tmp などではなく，
           自分だけが書き込めるディレクトリ）を指定すること．NULL の場合はカレントディレクトリがその条件を満たすこと．

@retval 1以上  受信したファイルのサイズ(Byte)（ヘッダを含む）
@retval 0      正常切断
@retval JBXL_SSL_RECV_ERROR    受信エラー
@retval JBXL_NET_RECV_TIMEOUT  タイムアウトした．
@retval JBXL_FILE_WRITE_ERROR  作業ファイルへの書き込みに失敗した．作業ファイルは削除され，*recvfn は NULL になる．
*/
int   save_https_xml(int cofd, SSL* ssl, tList** pl, tXML** xml, char** recvfn, const char* wdir, int timeout, int* state)
{
    int header;

    if (pl==NULL || recvfn==NULL) return 0;

    *pl = NULL;
    if (xml!=NULL) *xml = NULL;
    // 作業ファイルを排他作成し（他人が先に用意したファイルやリンクには書き込まない），そのストリームに受信データを書き込む．
    // 名前で開き直さないので，作成から書き込みまでの間にファイルを差し替えられることもない．
    FILE* tmpfp = create_temp_file(wdir, WORK_FILENAME_LEN, recvfn);
    if (tmpfp==NULL) return JBXL_FILE_DESTOPEN_ERROR;

    int cc = recv_https_file_fp(cofd, ssl, pl, *recvfn, tmpfp, wdir, timeout, &header, state);   // tmpfp は必ず閉じられる
    if (cc<=0 || *pl==NULL) {                   // エラー，または正常切断．作業ファイルを片付ける
        unlink(*recvfn);
        free(*recvfn);
        *recvfn = NULL;
        if (cc==0) return 0;
        if (cc==JBXL_FILE_WRITE_ERROR) return cc;
        return JBXL_SSL_RECV_ERROR;
    }

    if (header) {                               // ヘッダのみ．作業ファイルを片付ける
        unlink(*recvfn);
        free(*recvfn);
        *recvfn = NULL;
    }
    else {

        if (xml!=NULL && *pl!=NULL && *recvfn!=NULL && cc>0) {
            Buffer buf = search_protocol_header(*pl, (char*)"Content-Type", 1);
            *xml = xml_parse_file(*recvfn);
            if (*xml!=NULL && (*xml)->state<0) del_all_xml(xml);
            free_Buffer(&buf);
        }
    }

    return  cc;
}


#endif  //  ENABLE_SSL
