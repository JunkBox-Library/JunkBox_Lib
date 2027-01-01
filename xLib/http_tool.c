/** 
@brief   HTTP ツールライブラリ
@file    http_tool.c
@author  Fumi.Iseki (C)

@attention
opensslライブラリが無くても使用できるように https_tool とは分離
*/

#ifdef CPLUSPLUS
    #undef CPLUSPLUS
#endif


#include <limits.h>

#include "http_tool.h"
#include "http_file_internal.h"


////////////////////////////////////////////////////////////////////////////////////////////////////////
// Basic Function.  
//

/**
int  send_http_header(int sofd, tList* pp, int mode)

ヘッダリストの内容を HTTP通信で送信する．
ヘッダ中の Content-Length の値は操作しない．

@param  sofd    接続相手へのソケット
@param  pp      送信するヘッダが格納されるリストへのポインタ．
@param  mode    @b ON:  ヘッダリスト内にコンテンツの一部があればそれも送信する．
@param  mode    @b OFF: ヘッダリスト内にコンテンツの一部があっても送信しない．

@retval  0以上  mode==OFF: 送信した全データバイト数．
                mode==ON : 送信したコンテンツのバイト数．
@retval  0未満  エラー
@retval  JBXL_ARGS_ERROR  リストへのポインタが NULL

@code
    tList* http_header = NULL;
    tList* http_length = NULL;
    tList* http_data   = NULL;
    tList* pp = NULL;

    pp = http_header = add_tList_node_bystr(pp, 0, 0, HDLIST_FIRST_LINE_KEY, "POST /test.php HTTP/1.1", NULL, 0);
    pp               = add_tList_node_bystr(pp, 0, 0, "Content-Type", "application/x-www-form-urlencoded", NULL, 0);
    pp               = add_tList_node_bystr(pp, 0, 0, "Connection", "close",  NULL, 0);
    pp = http_length = add_tList_node_bystr(pp, 0, 0, "Content-Length", "", NULL, 0);
    pp               = add_tList_node_bystr(pp, 0, 0, HDLIST_END_KEY, "",  NULL, 0);
    pp = http_data   = add_tList_node_bystr(pp, 0, 0, HDLIST_CONTENTS_KEY,  "", NULL, 0);

    copy_i2Buffer((int)buf.vldsz, &(http_length->ldat.val));
    copy_Buffer(&buf, &(http_data->ldat.val));
    send_http_header(sock, http_header, ON);
@endcode
*/
int  send_http_header(int sofd, tList* pp, int mode)
{
    int    hs=0, sz=0;
    Buffer buf;

    if (pp==NULL) return JBXL_ARGS_ERROR;

    buf = restore_protocol_header(pp, (char*)": ", mode, &hs);
    if (buf.vldsz>0) {
        sz  = tcp_send_Buffer(sofd, &buf);
        if (mode==ON) sz = sz - hs;
    }

    free_Buffer(&buf);
    return sz;
}


/**
Buffer  rebuild_http_Buffer(tList* pl, Buffer* buf)

ヘッダリスト pl とコンテンツ buf から，送信用の HTTPメッセージを組み立てる．
Content-Length ヘッダがあれば，その値を buf のサイズに書き換える（plを変更する）．

@param  pl   ヘッダのリスト．NULLの場合は bufのコピーを返す．
@param  buf  コンテンツ．NULL または buf->bufが NULLの場合はヘッダだけを組み立てる．

@return HTTPメッセージ．要 free_Buffer()．
        失敗した場合は buf==NULL．メモリ不足の場合は state==JBXL_MALLOC_ERROR
*/
Buffer  rebuild_http_Buffer(tList* pl, Buffer* buf)
{
    Buffer rbd;
    int nobody = FALSE;

    if (pl==NULL) {
        if (buf==NULL) return init_Buffer();
        rbd = dup_Buffer(*buf);
        return rbd;
    }
    if (buf==NULL || buf->vldsz<0 || buf->buf==NULL) nobody = TRUE;

    if (!nobody) {
        // Content-Length の書き換え
        tList* pp = pl;
        while(pp!=NULL) {
            if (pp->ldat.key.buf!=NULL && !strcasecmp((const char*)(pp->ldat.key.buf), "Content-Length")) {
                if (copy_i2Buffer(buf->vldsz, &(pp->ldat.val))<0) {
                    rbd = init_Buffer();
                    rbd.state = JBXL_MALLOC_ERROR;
                    return rbd;
                }
                break;
            }
            pp = pp->next;
        }
    }

    rbd = restore_protocol_header(pl, (char*)": ", OFF, NULL);
    if (!nobody && rbd.buf!=NULL && cat_Buffer(buf, &rbd)<0) {
        free_Buffer(&rbd);
        rbd.state = JBXL_MALLOC_ERROR;
    }

    return rbd;
}


/**
int  send_http_Buffer(int sofd, tList* pl, Buffer* buf)

ヘッダとバッファの内容を HTTP通信で送信する．

@param  sofd   接続相手へのソケット
@param  pl     ファイルに先立って送信されるヘッダが格納されるリストへのポインタ．
@param  buf    送信するコンテンツが格納された Buffer変数へのポインタ．

@retval  0以上 送信したデータの全サイズ(Byte)
@retval  JBXL_ARGS_ERROR  リストへのポインタが NULL
*/
int  send_http_Buffer(int sofd, tList* pl, Buffer* buf)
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
    sz  = tcp_send_Buffer(sofd, &snd);
    free_Buffer(&snd);

    return sz;
}


static int  read_http_file(const char* fname, Buffer* body)
{
#ifdef WIN32
    FILE* fp = fopen(fname, "rb");
    if (fp==NULL) return JBXL_FILE_OPEN_ERROR;
    struct _stat64 info;
    int regular = (_fstat64(_fileno(fp), &info)==0 && (info.st_mode & _S_IFMT)==_S_IFREG);
#else
    int fd = open(fname, O_RDONLY | O_NONBLOCK);
    if (fd<0) return JBXL_FILE_OPEN_ERROR;
    FILE* fp = fdopen(fd, "rb");
    if (fp==NULL) {
        close(fd);
        return JBXL_FILE_OPEN_ERROR;
    }
    struct stat info;
    int regular = (fstat(fd, &info)==0 && S_ISREG(info.st_mode));
#endif
    body->vldsz = 0;
    int result = JBXL_FILE_READ_ERROR;
    if (regular && info.st_size>=0 && info.st_size<INT_MAX) {
        int size = (int)info.st_size;
        result = 0;
        if (size>0) {
            *body = make_Buffer(size);
            if (body->buf==NULL) result = JBXL_MALLOC_ERROR;
            else if (fread(body->buf, 1, (size_t)size, fp)!=(size_t)size) {
                free_Buffer(body);
                result = JBXL_FILE_READ_ERROR;
            }
            else body->vldsz = size;
        }
    }
    fclose(fp);
    return result;
}


int  prepare_http_file_message(tList* pl, const char* fname, Buffer* header, Buffer* body)
{
    if (pl==NULL) return JBXL_ARGS_ERROR;
    body->vldsz = 0;
    if (fname!=NULL) {
        int ret = read_http_file(fname, body);
        if (ret<0) return ret;
    }

    char length[20];
    snprintf(length, sizeof(length), "%d", body->vldsz);
    for (tList* pp=pl; pp!=NULL; pp=pp->next) {
        const char* key = (const char*)pp->ldat.key.buf;
        if (key==NULL) return JBXL_ARGS_ERROR;
        if (!strcmp(key, HDLIST_END_KEY)) break;
        if (!strcasecmp(key, "Content-Length")) {
            int ret = copy_s2Buffer(length, &pp->ldat.val);
            if (ret<0) return ret;
        }
    }

    *header = restore_protocol_header(pl, (char*)": ", OFF, NULL);
    if (header->buf==NULL) return JBXL_MALLOC_ERROR;
    if (header->vldsz>INT_MAX-body->vldsz) return JBXL_TOOLS_BUFSZ_ERROR;
    return 0;
}


static int  send_http_bytes(int sofd, const unsigned char* data, int size)
{
    int sent = 0;
    while (sent<size) {
        int count = tcp_send(sofd, (char*)data+sent, size-sent);
        if (count<=0) return count<0 ? count : JBXL_NET_SEND_ERROR;
        sent += count;
    }
    return sent;
}


/**
int  send_http_file(int sofd, tList* pl, const char* fname)

ヘッダとファイルの内容を HTTP通信で送信する．

@param  sofd   接続相手へのソケット
@param  pl     ファイルに先立って送信されるヘッダが格納されるリストへのポインタ．
@param  fname  送信するファイル名．ヘッダのみ送る場合は NULL

@retval  0以上 送信したデータの全サイズ(Byte)
@retval  0未満 エラー
*/
int  send_http_file(int sofd, tList* pl, const char* fname)
{
    Buffer header = init_Buffer();
    Buffer body = init_Buffer();

    int ret = prepare_http_file_message(pl, fname, &header, &body);
    if (ret>=0) ret = send_http_bytes(sofd, header.buf, header.vldsz);
    if (ret>=0) {
        int sent = send_http_bytes(sofd, body.buf, body.vldsz);
        ret = sent<0 ? sent : ret+sent;
    }

    free_Buffer(&header);
    free_Buffer(&body);
    return ret;
}


// HTTPメッセージの先頭の文字列と，そのメソッド番号．get_http_method() と is_http_method_prefix() で使う．
static const struct {
    const char* token;
    int         method;
} http_method_tokens[] = {
    { "GET ",       HTTP_GET_METHOD       },
    { "PUT ",       HTTP_PUT_METHOD       },
    { "POST ",      HTTP_POST_METHOD      },
    { "DELETE ",    HTTP_DELETE_METHOD    },
    { "OPTIONS ",   HTTP_OPTIONS_METHOD   },
    { "HEAD ",      HTTP_HEAD_METHOD      },
    { "TRACE ",     HTTP_TRACE_METHOD     },
    { "CONNECT ",   HTTP_CONNECT_METHOD   },
    { "PATCH ",     HTTP_PATCH_METHOD     },
    { "LINK ",      HTTP_LINK_METHOD      },
    { "UNLINK ",    HTTP_UNLINK_METHOD    },
    { "HTTP/",      HTTP_RESPONSE_METHOD  },
    // WebDAV
    { "PROPFIND ",  HTTP_PROPFIND_METHOD  },
    { "PROPPATCH ", HTTP_PROPPATCH_METHOD },
    { "MKCOL ",     HTTP_MKCOL_METHOD     },
    { "COPY ",      HTTP_COPY_METHOD      },
    { "MOVE ",      HTTP_MOVE_METHOD      },
    { "LOCK ",      HTTP_LOCK_METHOD      },
    { "UNLOCK ",    HTTP_UNLOCK_METHOD    },
    { NULL,         HTTP_UNKNOWN_METHOD   }
};


/*
受信データ data（len バイト）が，いずれかのメソッド文字列の途中までと一致するか（まだ判定できないか）．
大文字小文字は区別しない（get_http_method() と同じ）．
*/
static int  is_http_method_prefix(const unsigned char* data, int len)
{
    for (int i=0; http_method_tokens[i].token!=NULL; i++) {
        const char* token = http_method_tokens[i].token;
        int n = (int)strlen(token);
        if (len>=n) continue;
        int j = 0;
        while (j<len && toupper(data[j])==toupper((unsigned char)token[j])) j++;
        if (j==len) return TRUE;
    }
    return FALSE;
}


/**
int  find_http_header_end(const unsigned char* data, int len)

受信データ中の HTTPヘッダの終わり（空行）を探す．行末は LF または CR LF．

@return ヘッダの終わり（空行の直後）までの長さ．見つからない場合は -1
*/
int  find_http_header_end(const unsigned char* data, int len)
{
    if (data==NULL) return -1;
    for (int i=0; i<len; i++) {
        if (data[i]!='\n') continue;
        if (i+1<len && data[i+1]=='\n') return i + 2;
        if (i+2<len && data[i+1]=='\r' && data[i+2]=='\n') return i + 3;
    }
    return -1;
}


/**
int  read_http_header(int sock, void* context, http_chunk_reader reader, tList** pl, int* len, int tm, FILE* fp, int* state, int recv_error)

recv_http_header() と recv_https_header() の共通処理．

ヘッダの終わり（空行）まで受信してから，まとめてリストに分解する．
受信のたびに分解すると，1行が 2回の受信に分かれた場合に，後半が別のヘッダとして登録されてしまうため．
ヘッダの長さ（先頭から空行の直後まで．同時に受信したボディは含めない）が HTTP_HEADER_MAX_SIZE を超える場合はエラーにする．
ちょうど HTTP_HEADER_MAX_SIZE バイトのヘッダは受け付ける．

@param  reader      1回分のデータを受信する関数．
@param  recv_error  受信できなかった場合に返すエラー番号．
@return recv_http_header() と同じ
*/
int  read_http_header(int sock, void* context, http_chunk_reader reader, tList** pl, int* len, int tm, FILE* fp, int* state, int recv_error)
{
    int  cc = 0, sz = 0;
    int  com = HTTP_UNKNOWN_METHOD;
    int  decided = FALSE;
    int  connect = TRUE;

    if (sock<=0 || reader==NULL) return JBXL_ARGS_ERROR;
    if (pl==NULL || len==NULL)   return JBXL_ARGS_ERROR;
    *len = HTTP_HEADER_UNKNOWN_LEN;
    *pl  = NULL;

    Buffer mbuf = make_Buffer(RECVBUFSZ);
    Buffer hbuf = make_Buffer(RECVBUFSZ);
    if (mbuf.buf==NULL || hbuf.buf==NULL) {
        free_Buffer(&mbuf);
        free_Buffer(&hbuf);
        return JBXL_MALLOC_ERROR;
    }

    Loop {
        cc = reader(sock, context, &mbuf, tm);
        if (cc<=0) {
            connect = FALSE;
            break;
        }
        if (fp!=NULL) fwrite(mbuf.buf, cc, 1, fp);
        if (cat_Buffer(&mbuf, &hbuf)<0) {
            cc = JBXL_MALLOC_ERROR;
            connect = FALSE;
            break;
        }
        sz += cc;

        // メソッドの判定（先頭が短く，まだ判定できない場合は続けて受信する）
        if (!decided) {
            if (is_http_method_prefix(hbuf.buf, hbuf.vldsz)) continue;
            com = get_http_method((char*)hbuf.buf);
            decided = TRUE;
            if (com==HTTP_UNKNOWN_METHOD) break;            // HTTPではない
        }

        // ヘッダの長さは終わり（空行の直後）までのバイト数で判定する．同じ受信で届いたボディは含めない．
        int hlen = find_http_header_end(hbuf.buf, hbuf.vldsz);
        if (hlen>0) {
            if (hlen>HTTP_HEADER_MAX_SIZE) {                // 終わりは見つかったが，上限を超えている
                cc = JBXL_NET_BUFSZ_ERROR;
                connect = FALSE;
            }
            break;
        }
        // 終わりが見つからないまま上限を超えた（終わりは必ず上限より後になる）
        if (hbuf.vldsz>HTTP_HEADER_MAX_SIZE) {
            cc = JBXL_NET_BUFSZ_ERROR;
            connect = FALSE;
            break;
        }
    }
    free_Buffer(&mbuf);

    // ヘッダが長すぎる．受信データは解析せずに（get_protocol_header_list() を呼ばずに）捨てる
    if (cc==JBXL_NET_BUFSZ_ERROR) {
        free_Buffer(&hbuf);
        if (state!=NULL) *state = FALSE;
        return JBXL_NET_BUFSZ_ERROR;
    }

    if (!decided && hbuf.vldsz>0) com = get_http_method((char*)hbuf.buf);  // 判定前に切断された

    if (com>HTTP_UNKNOWN_METHOD) {
        *pl = get_protocol_header_list(hbuf, ':', TRUE, TRUE);
        if (*pl==NULL && cc>=0) cc = JBXL_MALLOC_ERROR;
    }
    else {
        if (hbuf.vldsz>0) {
            Buffer key = make_Buffer_str(HDLIST_CONTENTS_KEY);
            *pl = add_tList_node_Buffer(NULL, key, hbuf);
            free_Buffer(&key);
        }
        *len = HTTP_HEADER_NOT_HTTP;
        connect = FALSE;
    }
    free_Buffer(&hbuf);

    if (*pl!=NULL) (*pl)->ldat.id = com;
    if (state!=NULL) *state = connect;
    //
    if (cc==JBXL_MALLOC_ERROR) {                                 // メモリ不足
        del_tList(pl);
        return cc;
    }
    if (sz==0 && cc==0) return 0;      // 正常切断
    if (sz==0 && cc<0)  return recv_error;
    if (*pl==NULL)      return recv_error;
    if (*len==HTTP_HEADER_NOT_HTTP) return sz;

    if (strncasecmp_tList(*pl, HDLIST_END_KEY, 0, 1)==NULL ||
        read_http_body_length(*pl, len)<0) {
        del_tList(pl);
        if (state!=NULL) *state = FALSE;
        return JBXL_NET_RECV_ERROR;
    }
    if (com==HTTP_GET_METHOD && *len==HTTP_HEADER_UNKNOWN_LEN) *len = 0;

    if (*len==HTTP_HEADER_UNKNOWN_LEN) {
        if (get_http_version_num(*pl)<=1.0 && get_http_status_num(*pl)>=200) {
            if (is_http_header_field(*pl, (char*)"Connection", (char*)"close", 1)) {
                *len = HTTP_HEADER_CLOSED_SESSION;
            }
        }
    }

    return sz;
}


/**
int  recv_http_header(int sofd, tList** pl, int* len, int tm, FILE* fp, int* state)

HTTP通信のヘッダ部分を受信して，リストに格納する．@n
NULLでない fp が指定された場合，受信した全てのデータをファイルに保存する．
受信したデータが HTTPでない場合は，*pl の HDLIST_CONTENTS_KEY の値として受信データを格納する．

@param       sofd   接続相手へのソケット
@param[out]  *pl    ヘッダ情報が格納されるリストへのポインタ．NULLなら格納しない．
                    (*pl)->ldat.id に HTTPデータのコマンド種別が入る．(HTTP_GET_METHOD など)
@param[out]  len    ヘッダ中の "Content-Length" の値（正の値）. 
                    "Content-Length" が存在しなければ @b HTTP_HEADER_UNKNOWN_LEN (0未満)．
                    チャンク形式なら @b HTTP_HEADER_CHUNKED (0未満)．
                    引き続く1回のセッション内でボディを転送するのなら，@b HTTP_HEADER_CLOSED_SESSION (0未満)．
                    受信データが HTTP でないなら @b HTTP_HEADER_NOT_HTTP @b (0未満)．
@param       tm     タイムアウト秒数．
@param       fp     受信した全てのデータを保存するためのファイルポインタ．NULLの場合は保存しない．
@param[out]  state  サーバとの接続状態．接続中なら TRUE．切断した場合は FALSE．NULLを指定しても良い．

@retval 0以上  受信した全バイト数
@retval 0      正常切断
@retval JBXL_NET_RECV_ERROR   受信エラー
@retval JBXL_NET_BUFSZ_ERROR  ヘッダ（空行の直後まで）が HTTP_HEADER_MAX_SIZE バイトを超える
@retval JBXL_MALLOC_ERROR     メモリ不足
@retval JBXL_ARGS_ERROR       無効な sofdを指定した または len にNULL を指定した
*/
static int http_header_read(int sofd, void* context, Buffer* buf, int tm)
{
    UNUSED(context);
    return tcp_recv_Buffer_wait(sofd, buf, tm);
}


int  recv_http_header(int sofd, tList** pl, int* len, int tm, FILE* fp, int* state)
{
    return read_http_header(sofd, NULL, http_header_read, pl, len, tm, fp, state, JBXL_NET_RECV_ERROR);
}


/**
int  recv_http_content(int sofd, Buffer* buf, int len, int tm, FILE* fp, int* state)

HTTPメッセージで recv_http_header() で受信したヘッダに引き続いて，コンテンツを受信する．

fp がNULLでなければ，受信データ（コンテンツ）はファイルにも保存される．

@param          sofd   接続相手へのソケット
@param[in,out]  buf    全コンテンツを保存する変数．最初に，recv_https_header()で受信したコンテンツ部分を入れて置く．
@param          len    受信したヘッダの "Content-Length" の値．受信データのサイズのチェックに使用する．
@param          tm     タイムアウト秒数．
@param          fp     受信したコンテンツを保存するファイルディスクリプタ．NULLなら保存しない．
@param[out]     state  サーバとの接続状態．接続中なら TRUE．切断した場合は FALSE．NULLを指定しても良い．

@retval 0以上   全コンテンツのサイズ(Byte)．recv_https_header()で受信したコンテンツ部分を含む．
@retval 0未満   エラー．JBXL_ARGS_ERROR: bufが NULL，JBXL_MALLOC_ERROR: メモリ不足．
                メモリ不足の場合は，受信したデータを失って通信を続けられないので，*stateを FALSE にする．
*/
int  recv_http_content(int sofd, Buffer* buf, int len, int tm, FILE* fp, int* state)
{
    int cc, sz;
    Buffer rcv;

    if (state!=NULL) *state = TRUE;
    if (buf==NULL) {
        if (state!=NULL) *state = FALSE;
        return JBXL_ARGS_ERROR;
    }

    sz = buf->vldsz>0 ? buf->vldsz : 0;
    if (sz>0 && fp!=NULL) fwrite(buf->buf, sz, 1, fp);

    // コンテンツの残りを受信
    rcv = make_Buffer(RECVBUFSZ);
    if (rcv.buf==NULL) {
        if (state!=NULL) *state = FALSE;
        return JBXL_MALLOC_ERROR;
    }
    while(sz<len) {
        //
        cc = tcp_recv_Buffer_wait(sofd, &rcv, tm);
        if (cc>0) {
            if (fp!=NULL) fwrite(rcv.buf, cc, 1, fp);
            if (cat_Buffer(&rcv, buf)<0) {
                if (state!=NULL) *state = FALSE;
                sz = JBXL_MALLOC_ERROR;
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


/**
int  recv_http_chunked(int sofd, Buffer* buf, int tm, FILE* fp, int* state)

HTTPメッセージで recv_http_header() で受信したヘッダに引き続いて，Chunkモードのコンテンツデータを受信する．

fp がNULLでなければ，受信データ（コンテンツ）はファイルにも保存される．

@param          sofd   接続相手へのソケット
@param[in,out]  buf    全コンテンツを保存する変数．最初に，recv_https_header()で受信したコンテンツ部分を入れて置く．
@param          tm     タイムアウト秒数．
@param          fp     受信したコンテンツを保存するファイルディスクリプタ．NULLなら保存しない．
@param[out]     state  サーバとの接続状態．接続中なら TRUE．切断した場合は FALSE．NULLを指定しても良い．

@retval 0以上   全コンテンツのサイズ(Byte)．recv_https_header()で受信したコンテンツ部分を含む．
@retval 0未満   エラー
*/
static int http_chunk_read(int sofd, void* context, Buffer* buf, int tm)
{
    UNUSED(context);
    return tcp_recv_Buffer_wait(sofd, buf, tm);
}


int  recv_http_chunked(int sofd, Buffer* buf, int tm, FILE* fp, int* state)
{
    return read_http_chunks(sofd, NULL, http_chunk_read, buf, tm, fp, state);
}


/**
int  recv_http_chunked_remain(int sofd, Buffer* buf, int chnksz, int tm)

chunk の残りのデータを読み込む．次の chunkのデータも読み込まれる可能性がある．

@param          sofd    接続相手へのソケット
@param[in,out]  buf     残りのコンテンツを保存する変数．最初に，recv_http_header()で受信したコンテンツ部分を入れて置く．
@param          chnksz  最低限読み込むべきサイズ．chunkのサイズ
@param          tm      タイムアウト秒数．

@retval 1以上   読み込んだコンテンツのサイズ(Byte)．recv_http_header()で受信したコンテンツ部分を含む．
@retval 0以下   エラー．JBXL_ARGS_ERROR: bufが NULL，JBXL_MALLOC_ERROR: メモリ不足．
                既に chnksz 以上のデータがある場合も 0 を返す．
*/
int  recv_http_chunked_remain(int sofd, Buffer* buf, int chnksz, int tm)
{
    int cc = 0;
    if (buf==NULL) return JBXL_ARGS_ERROR;
    int sz = buf->vldsz>0 ? buf->vldsz : 0;
    if (chnksz<=sz) return 0;

    Buffer rcv = make_Buffer(RECVBUFSZ);
    if (rcv.buf==NULL) return JBXL_MALLOC_ERROR;

    while (chnksz>sz) {
        //memset(rcv.buf, 0, cc);
        cc = tcp_recv_Buffer_wait(sofd, &rcv, tm);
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
int  recv_http_closed(int sofd, Buffer* buf, int tm, FILE* fp)

HTTPメッセージで recv_http_header() で受信したヘッダに引き続いて，長さ不明のコンテンツデータを受信する．
この命令で残りの全てのヘッダを読み込む．

fp がNULLでなければ，受信データ（コンテンツ）はファイルにも保存される．

@param          sofd   接続相手へのソケット
@param[in,out]  buf    全コンテンツを保存する変数．最初に，recv_https_header()で受信したコンテンツ部分を入れて置く．
@param          tm     タイムアウト秒数．
@param          fp     受信したコンテンツを保存するファイルディスクリプタ．NULLなら保存しない．

@retval 0以上   全コンテンツのサイズ(Byte)．recv_https_header()で受信したコンテンツ部分を含む．
@retval 0未満   エラー．JBXL_ARGS_ERROR: bufが NULL，JBXL_MALLOC_ERROR: メモリ不足，
                JBXL_NET_RECV_TIMEOUT: タイムアウト．
*/
int  recv_http_closed(int sofd, Buffer* buf, int tm, FILE* fp)
{
    int cc, sz, tout;
    Buffer rcv;

    if (buf==NULL) return JBXL_ARGS_ERROR;
    sz = buf->vldsz>0 ? buf->vldsz : 0;

    rcv = make_Buffer(RECVBUFSZ);
    if (rcv.buf==NULL) return JBXL_MALLOC_ERROR;
    while ((tout=recv_wait(sofd, tm))){
        cc = tcp_recv_Buffer(sofd, &rcv);
        if (cc>0) {
            if (fp!=NULL) fwrite(rcv.buf, cc, 1, fp);
            if (cat_Buffer(&rcv, buf)<0) {
                free_Buffer(&rcv);
                return JBXL_MALLOC_ERROR;
            }
            sz += cc;
        }
        else {
            break;
        }
        //memset(rcv.buf, 0, cc);
    }
    free_Buffer(&rcv);

    if (!tout) return JBXL_NET_RECV_TIMEOUT;

    return sz;
}


/**
int  recv_http_Buffer(int sofd, tList** pl, Buffer* buf, int tsecond, int* hdonly, int* state, int nochunk)

HTTPメッセージを受信して，Buffer変数 *bufに保存する．gzipのエンコード処理は行わない．

bufのバッファ領域は予め確保されていること．

@param       sofd      接続相手へのソケット
@param[out]  *pl       受信したヘッダが格納されるリストへのポインタ．必要ないなら NULLでも良い．
@param[out]  buf       コンテンツを格納する Buffer変数へのポインタ．バッファ部は予め確保して置く． 
@param       tsecond   最初の受信までのタイムアウト(s)
@param[out]  hdonly    データがヘッダのみの場合は TRUE, コンテンツもある場合は FALSE．NULLを指定しても良い．
@param[out]  state     サーバとの接続状態．接続中なら TRUE．切断した場合は FALSE．NULLを指定しても良い．
@param       nochunk   chunkデータを処理しない

@retval 0以上         受信したコンテンツのサイズ(Byte)
@retval JBXL_NET_RECV_ERROR   受信エラー
@retval JBXL_ARGS_ERROR        buf エラー
@retval JBXL_NET_RECV_TIMEOUT  タイムアウトした．
@retval JBXL_MALLOC_ERROR      メモリ不足

HTTPでないデータを受信した場合は，そのデータを bufに入れて，そのサイズを返す．
*/
int  recv_http_Buffer(int sofd, tList** pl, Buffer* buf, int tsecond, int* hdonly, int* state, int nochunk)
{
    int    cc=0, hs, len;
    int    connect;
    Buffer cnt;
    tList* lp;

    if (buf==NULL || buf->buf==NULL) return JBXL_ARGS_ERROR;
    if (hdonly!=NULL) *hdonly = FALSE;

    clear_Buffer(buf);

    // ヘッダの受信
    hs = recv_http_header(sofd, &lp, &len, tsecond, NULL, &connect);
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
            cc = recv_http_content(sofd, buf, len, tsecond, NULL, &connect);
        }
        else if (len==HTTP_HEADER_CHUNKED) {
            connect = HTTP_HEADER_CHUNKED;
            if (!nochunk) {
                cc = recv_http_chunked(sofd, buf, tsecond, NULL, &connect);
            }
        }
        else {  //if (len==HTTP_HEADER_CLOSED_SESSION) {
            cc = recv_http_closed(sofd, buf, tsecond, NULL);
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



static int  recv_http_file_core(int sofd, tList** pl, const char* fname, FILE** pfp, const char* wdir, int tsecond, int* hdonly, int* state);


/**
int  recv_http_file(int sofd, tList** pl, const char* fname, const char* wdir, int tsecond, int* hdonly, int* state)

HTTPメッセージを受信して，コンテンツをファイルに保存する．Encodingが gzipの場合は展開する．

@param       sofd      接続相手へのソケット
@param[out]  *pl       受信したヘッダが格納されるリストへのポインタ．
@param       fname     保存するファイル名
@param       wdir      作業用ディレクトリを指定．NULLの場合は fname と同じディレクトリ（gzip の展開に使う）．
@param       tsecond   最初の受信までのタイムアウト(s)
@param[out]  hdonly    データがヘッダのみの場合は TRUE, コンテンツもある場合は FALSE．NULLを指定しても良い．
@param[out]  state     サーバとの接続状態．接続中なら TRUE．切断した場合は FALSE．NULLを指定しても良い．

@attention gzip の展開（gz_decode_file_replace()）は fname をパス名で開き直し，名前の変更で置き換える．
           wdir と fname のディレクトリには，第三者がファイルを作成・差し替えできないディレクトリ（共有の /tmp などではなく，
           自分だけが書き込めるディレクトリ）を指定すること．

@retval  1以上  受信したファイルのサイズ(Byte)（ヘッダを含む）
@retval  0      正常切断
@retval  JBXL_NET_RECV_ERROR    受信エラー
@retval  JBXL_NET_RECV_TIMEOUT  タイムアウトした．
@retval  JBXL_MALLOC_ERROR      メモリ不足
@retval  JBXL_FILE_OPEN_ERROR   ファイル fname を作成できない．
@retval  JBXL_FILE_WRITE_ERROR  ファイル fname への書き込みに失敗した．
@retval  その他の負数           gzipの展開（gz_decode_file_replace()）に失敗した．

fname が NULLの場合，コンテンツは保存しない（受信して捨てる）．
エラーの場合も *pl には受信したヘッダが入っていることがある．
*/
int  recv_http_file(int sofd, tList** pl, const char* fname, const char* wdir, int tsecond, int* hdonly, int* state)
{
    return recv_http_file_core(sofd, pl, fname, NULL, wdir, tsecond, hdonly, state);
}


/*
int  recv_http_file_fp(int sofd, tList** pl, const char* fname, FILE* fp, const char* wdir, int tsecond, int* hdonly, int* state)

recv_http_file() と同じだが，コンテンツは fname を開き直さずに，既に開いているストリーム fp に書き込む．
fp は fname を書き込み用に開いたもの（create_temp_file() で排他作成したものなど）．
gzip の展開は fp を閉じた後に fname に対して行う．

fp はこの関数が引き取り，どの場合も（エラー，ヘッダのみの場合も）必ず fclose() する．
*/
static int  recv_http_file_fp(int sofd, tList** pl, const char* fname, FILE* fp, const char* wdir, int tsecond, int* hdonly, int* state)
{
    int cc = recv_http_file_core(sofd, pl, fname, &fp, wdir, tsecond, hdonly, state);
    if (fp!=NULL) fclose(fp);       // 書き込まずに終わった場合
    return cc;
}


/*
recv_http_file() の本体．
pfp が NULL でなく *pfp が NULL でなければ，コンテンツは fname を開き直さずに *pfp に書き込み，閉じて *pfp を NULL にする．
*/
static int  recv_http_file_core(int sofd, tList** pl, const char* fname, FILE** pfp, const char* wdir, int tsecond, int* hdonly, int* state)
{
    int    cc=0, hs, len;
    Buffer buf, cnt;
    FILE*  fp = NULL;
    int   connect;

    if (hdonly!=NULL) *hdonly = FALSE;

    // ヘッダの受信
    hs = recv_http_header(sofd, pl, &len, tsecond, NULL, &connect);
    if (state!=NULL) *state = connect;
    if (hs<=0)  return hs;                                          // エラー
    if (len==0 || len==HTTP_HEADER_UNKNOWN_LEN) {                   // ヘッダのみ
        if (hdonly!=NULL) *hdonly = TRUE;
        return hs;
    }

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
                PRINT_MESG("RECV_HTTP_FILE: INFO: Chunk Size in Header = %d\n", chnksz);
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
            cc = recv_http_content(sofd, &buf, len, tsecond, NULL, &connect);
        }
        else if (len==HTTP_HEADER_CHUNKED) {
            cc = recv_http_chunked(sofd, &buf, tsecond, NULL, &connect);
        }
        else {  //if (len==HTTP_HEADER_CLOSED_SESSION) {
            cc = recv_http_closed(sofd, &buf, tsecond, NULL);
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
                        DEBUG_MODE PRINT_MESG("RECV_HTTP_FILE: WARNING: Content-Encoding is [%s]. But zlib is not installed!!\n", buf.buf);
                    #else
                        cc = gz_decode_file_replace(fname, wdir);
                        if (cc<0) {
                            free_Buffer(&buf);
                            if (state!=NULL) *state = connect;
                            return cc;
                        }
                        delete_protocol_header(pl, (char*)"Content-Encoding", 0);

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
                    DEBUG_MODE PRINT_MESG("RECV_HTTP_FILE: WARNING: unknown Content-Encoding [%s]\n", buf.buf);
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
int   save_http_xml(int cofd, tList** pl, tXML** xml, char** recvfn, const char* wdir, int timeout, int* state)

受信した XML通信データをファイルに保存

@param       cofd      接続相手へのソケット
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
@retval JBXL_NET_RECV_ERROR   受信エラー
@retval JBXL_NET_RECV_TIMEOUT  タイムアウトした．
*/
int   save_http_xml(int cofd, tList** pl, tXML** xml, char** recvfn, const char* wdir, int timeout, int* state)
{
    int header;

    if (pl==NULL || recvfn==NULL) return 0;

    *pl = NULL;
    if (xml!=NULL) *xml = NULL;
    // 作業ファイルを排他作成し（他人が先に用意したファイルやリンクには書き込まない），そのストリームに受信データを書き込む．
    // 名前で開き直さないので，作成から書き込みまでの間にファイルを差し替えられることもない．
    FILE* tmpfp = create_temp_file(wdir, WORK_FILENAME_LEN, recvfn);
    if (tmpfp==NULL) return JBXL_FILE_DESTOPEN_ERROR;

    int cc = recv_http_file_fp(cofd, pl, *recvfn, tmpfp, wdir, timeout, &header, state);     // tmpfp は必ず閉じられる
    if (cc<=0 || *pl==NULL) {                   // エラー，または正常切断．作業ファイルを片付ける
        unlink(*recvfn);
        free(*recvfn);
        *recvfn = NULL;
        if (cc==0) return 0;
        return JBXL_NET_RECV_ERROR;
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



////////////////////////////////////////////////////////////////////////////////////////////////////////
// Tools
//

int  get_http_method(char* data)
{
    for (int i=0; http_method_tokens[i].token!=NULL; i++) {
        if (ex_strcmp(http_method_tokens[i].token, data)) return http_method_tokens[i].method;
    }
    return HTTP_UNKNOWN_METHOD;
}


/**
int  is_http_header_field(tList* pl, char* field, char* value, int n)

HTTPのヘッダ部分で n番目の filed の値が valueなら TRUEを返し，違っていれば FALSEを返す．

@param  pl     ヘッダ情報が格納されるリストへのポインタ
@param  field  ヘッダ中の フィールド名．
@param  value  比較するフィールドの値．
@param  n      フィールドが複数あった場合は n番目のフィールドと比較する

@retval TRUE   フィールドの値が一致した．
@retval FALSE  フィールドの値が一致しなかった．
*/
int  is_http_header_field(tList* pl, char* field, char* value, int n)
{
    int ret = FALSE;

    Buffer hbuf = search_protocol_header(pl, field, n);
    if (hbuf.buf!=NULL) {
        if (!strcasecmp((char*)hbuf.buf, value)) {
            ret = TRUE;
        }
        free_Buffer(&hbuf);
    }

    return ret;
}


/**
int  get_http_header_method(tList* pl)

ヘッダ情報の格納された plから，HTTPコマンドとパスを取り出す．
*/
int  get_http_header_method(tList* pl)
{
    int ret = HTTP_UNKNOWN_METHOD;

    if (pl==NULL) return ret;

    Buffer hbuf = search_protocol_header(pl, (char*)HDLIST_FIRST_LINE_KEY, 1);
    if (hbuf.buf!=NULL) ret = get_http_method((char*)hbuf.buf);
    free_Buffer(&hbuf);

    return ret;
}


/**
void  set_http_host_header(tList* pl, const char* hname, unsigned short hport)

HTTPのヘッダ(pl)の Hostを hname:hport に書き換える．
Hostヘッダが無い場合は，最後に追加．
*/
void  set_http_host_header(tList* pl, char* hname, unsigned short hport)
{
    Buffer buf;
    char   num[LEN_INT];
    
    if (pl==NULL || hname==NULL) return;

    buf = make_Buffer(LBUF);
    if (buf.buf==NULL) return;
    snprintf(num, LEN_INT-1, "%d", hport);
    copy_s2Buffer(hname, &buf);
    cat_s2Buffer (":",   &buf);
    cat_s2Buffer (num,   &buf);

    set_protocol_header(pl, (char*)"Host", (char*)buf.buf, 1, ON);

    free_Buffer(&buf);
    return;
}


/**
void  dump_http_header(FILE* fp, tList* pp)

HTTPのヘッダ(pp)の内容をダンプする．キーや値が無いノードは (null) と表示する．
*/
void  dump_http_header(FILE* fp, tList* pp)
{
    if (fp==NULL) fp = stderr;

    if (pp!=NULL) {
        int image = FALSE;
        while(pp!=NULL) {
            tList_data ld = pp->ldat;
            if (ld.key.buf==NULL) ld.key.buf = (unsigned char*)"(null)";
            if (ld.val.buf==NULL) {
                ld.val.buf   = (unsigned char*)"(null)";
                ld.val.vldsz = 0;
            }
            if (!strcasecmp((const char*)ld.key.buf, "Content-Type")) {
                if (!strncasecmp((const char*)ld.val.buf, "image", 5)) image = TRUE;
                //else if (!strncasecmp((unsigned char*)ld.val.buf, "xxxx", 5)) image = TRUE;
            }

            if (!strcasecmp((const char*)ld.key.buf, HDLIST_CONTENTS_KEY) && image==TRUE) {
                fprintf(fp, "[%d] [%d] [%s] [%d]\n", ld.id, ld.lv, ld.key.buf, ld.val.vldsz);
                fdump(fp, (unsigned char*)ld.val.buf, ld.val.vldsz);
            }
            else {
                fprintf(fp, "[%d] [%d] [%s] [%s]\n", ld.id, ld.lv, ld.key.buf, ld.val.buf);
            }
            pp = pp->next;
        }
    }
    else {
        fprintf(fp, "(List is NULL)\n");
    }
    return;
}


int read_http_body_length(tList* list, int* length)
{
    int content = HTTP_HEADER_UNKNOWN_LEN;
    int chunked = FALSE;
    int framing = FALSE;
    for (tList* p=list; p!=NULL; p=p->next) {
        const char* key = (const char*)p->ldat.key.buf;
        const char* value = (const char*)p->ldat.val.buf;
        if (key==NULL) return JBXL_NET_RECV_ERROR;
        if (!strcmp(key, HDLIST_END_KEY)) break;
        if (!strcmp(key, HDLIST_CONTINUE) && framing) return JBXL_NET_RECV_ERROR;
        framing = FALSE;
        if (!strcasecmp(key, "Transfer-Encoding")) {
            if (value==NULL || strcasecmp(value, "chunked") || chunked) return JBXL_NET_RECV_ERROR;
            chunked = framing = TRUE;
        }
        if (!strcasecmp(key, "Content-Length")) {
            if (value==NULL) return JBXL_NET_RECV_ERROR;
            while (*value==' ' || *value=='\t') value++;
            if (*value<'0' || *value>'9') return JBXL_NET_RECV_ERROR;
            int size = 0;
            while (*value>='0' && *value<='9') {
                int digit = *value++-'0';
                if (size>(INT_MAX-digit)/10) return JBXL_NET_RECV_ERROR;
                size = size*10+digit;
            }
            while (*value==' ' || *value=='\t') value++;
            if (*value!='\0' || (content>=0 && content!=size)) return JBXL_NET_RECV_ERROR;
            content = size;
            framing = TRUE;
        }
    }
    if (chunked && content>=0) return JBXL_NET_RECV_ERROR;
    *length = chunked ? HTTP_HEADER_CHUNKED : content;
    return 0;
}


// Returns -2 when the size line is incomplete, and -1 when invalid.
static int http_chunk_size(const unsigned char* data, int available, int* header)
{
    int digits = 0, size = 0, extension = FALSE;
    for (int i=0; i<available && i<LBUF; i++) {
        unsigned char c = data[i];
        if (c=='\r') {
            if (i+1==available) return -2;
            if (data[i+1]!='\n' || digits==0 || size>INT_MAX-i-4) return -1;
            *header = i+2;
            return size;
        }
        if (c=='\n' || c=='\0') return -1;
        if (c==';') extension = TRUE;
        if (extension) continue;
        int digit;
        if (c>='0' && c<='9') digit = c-'0';
        else if (c>='a' && c<='f') digit = c-'a'+10;
        else if (c>='A' && c<='F') digit = c-'A'+10;
        else return -1;
        if (size>(INT_MAX-digit)/16) return -1;
        size = size*16+digit;
        digits++;
    }
    return available>=LBUF ? -1 : -2;
}


int read_http_chunks(int sock, void* context, http_chunk_reader read_chunk, Buffer* buf, int tm, FILE* fp, int* state)
{
    if (state!=NULL) *state = FALSE;
    if (buf==NULL) return JBXL_ARGS_ERROR;

    Buffer pending = init_Buffer();
    Buffer received = make_Buffer(RECVBUFSZ);
    int result = JBXL_MALLOC_ERROR;
    int total = 0;
    if (received.buf==NULL) return result;
    if (buf->vldsz>0) {
        result = cat_Buffer(buf, &pending);
        if (result<0) goto done;
    }
    if (buf->buf!=NULL) clear_Buffer(buf);

    for (;;) {
        int available = pending.vldsz>0 ? pending.vldsz : 0;
        int header = 0;
        int size = http_chunk_size(pending.buf, available, &header);
        if (size==-1) {
            result = JBXL_NET_RECV_ERROR;
            break;
        }
        if (size==0) {
            int end = header;
            // A last chunk ends with an empty trailer line.
            for (;;) {
                int line = end;
                while (end+1<available && !(pending.buf[end]=='\r' && pending.buf[end+1]=='\n')) end++;
                if (end+1>=available) break;
                if (end==line) {
                    if (fp!=NULL && total>0 && fwrite(buf->buf, 1, (size_t)total, fp)!=(size_t)total) {
                        result = JBXL_FILE_WRITE_ERROR;
                    }
                    else {
                        result = total;
                        if (state!=NULL) *state = TRUE;
                    }
                    goto done;
                }
                end += 2;
            }
            if (available>=RECVBUFSZ) {
                result = JBXL_NET_RECV_ERROR;
                break;
            }
            int count = read_chunk(sock, context, &received, tm);
            if (count<=0) {
                result = count<0 ? count : JBXL_NET_RECV_ERROR;
                break;
            }
            result = cat_Buffer(&received, &pending);
            if (result<0) break;
            continue;
        }
        if (size<0 || available<header+size+2) {
            int count = read_chunk(sock, context, &received, tm);
            if (count<=0) {
                result = count<0 ? count : JBXL_NET_RECV_ERROR;
                break;
            }
            result = cat_Buffer(&received, &pending);
            if (result<0) break;
            continue;
        }

        int end = header+size;
        if (pending.buf[end]!='\r' || pending.buf[end+1]!='\n') {
            result = JBXL_NET_RECV_ERROR;
            break;
        }
        result = cat_b2Buffer(pending.buf+header, buf, size);
        if (result<0) break;
        total += size;
        pending.vldsz = available-end-2;
        memmove(pending.buf, pending.buf+end+2, (size_t)pending.vldsz);
        pending.buf[pending.vldsz] = '\0';
    }

done:
    free_Buffer(&pending);
    free_Buffer(&received);
    return result;
}


/**
int  get_chunked_size(char* ptr, int* hdsz, int* tlsz)

データの先頭のチャンクのサイズを得る．
hdsz にChunkで使用されるデータのヘッダのサイズが入る．
tlsz にChunkで使用されるデータのトレーラのサイズが入る．

*hdsz + ck + *tlsz が全データサイズ
*/
int  get_chunked_size(char* ptr, int* hdsz, int* tlsz)
{
    if (hdsz!=NULL) *hdsz = 0;
    if (tlsz!=NULL) *tlsz = 0;
    if (ptr==NULL) return -1;
    size_t length = strlen(ptr);
    if (length>INT_MAX) return -1;
    int header;
    int size = http_chunk_size((unsigned char*)ptr, (int)length, &header);
    if (size<0) return -1;
    if (hdsz!=NULL) *hdsz = header;
    if (tlsz!=NULL && length>=(size_t)(header+size+2) &&
        ptr[header+size]=='\r' && ptr[header+size+1]=='\n') *tlsz = 2;
    return size;
}


// need free()
char*  get_http_header_date(time_t date) 
{
    char* buf = get_gmt_timestamp(date, "%a, %d %b %Y %H:%M:%S %Z");

    return buf;
}



///////////////////////////////////////////////////////////////////////////////////////////////////
// HTTP Simple Proxy
//

/**
void  simple_web_proxy(int bofd, char* myip, int tmout)

簡易WEBプロキシ．WWW通信をリレーする．

全てのHTTPプロトコルをサポートしている訳ではない．
接続はできる限りの範囲でしか維持しない．

@param  bofd   ブラウザとの通信ソケット
@param  myip   自分のIPアドレス．接続先がこのアドレスの場合は 127.0.0.1 に接続する．NULLの場合は置き換えない．
@param  tmout  タイムアウト(sec)

@attention
呼び出し側でソケット bofdをクローズすること．
これを使用する特別の理由が無い限りは「ヤリイカ」などを使用してください．
@attention
接続先の制限は行わない（CONNECT を含め，任意のホスト・ポートへ中継する）．また接続先が myip の場合は
127.0.0.1 に接続するので，ローカルホストだけで待ち受けているサービスにも外部から到達できる．
信頼できないネットワークに公開しないこと（オープンプロキシ・SSRF になる）．
*/
void  simple_web_proxy(int bofd, char* myip, int tmout)
{
    int    wofd = 0;
    int    len, cc, state;
    int    btm, wtm, keep, ready;
    char*  ipa;
    tList* pl;

    unsigned short sport = 0;
    Buffer  server, com;

    //DEBUG_MODE PRINT_MESG("[%d] SIMPLE_WEB_PROXY: Start Simple WEB Proxy.\n", (int)getpid());

    //init_rand();
    if (tmout<0) tmout = HTTP_PROXY_TIMEOUT;
    btm = wtm = tmout;
    keep = TRUE;

    ready = recv_wait(bofd, btm*10);

    while (ready && keep) {
        cc = recv_http_header(bofd, &pl, &len, tmout, NULL, &state);
        if (cc<=0) break;
        if (pl==NULL) break;

        /*
        DEBUG_MODE {
            PRINT_MESG("[%d] --- Web Proxy Request ---\n", getpid());
            print_tList(stderr, pl);
            PRINT_MESG("\n");
        }*/

        com = http_proxy_header_analyze(pl, &server, &sport, &btm, &keep);
        if (btm==0) btm = tmout;
        else        btm = Min(btm, 60);

        wofd = 0;
        if (server.buf!=NULL && sport!=0) {
            ipa = get_ipaddr_byname((char*)server.buf, AF_INET);
            if (ipa!=NULL && myip!=NULL && !strcmp(ipa, myip)) {
                free_Buffer(&server);
                server = make_Buffer_bystr("127.0.0.1");
            }
            freeNull(ipa);

            wofd = tcp_client_socket((char*)server.buf, sport);
            free_Buffer(&server);
        }

        if (wofd<=0) {
            free_Buffer(&com);
            del_tList(&pl);
            break;
        }

        // for HTTPS
        if (com.buf!=NULL && !strcasecmp((char*)com.buf, "CONNECT")) {
            cc = tcp_send(bofd, (char*)"HTTP/1.1 200 Connection established.\r\nProxy-Connection: close\r\n\r\n", 0);
            cc = tcp_relay(bofd, wofd, 5);

            del_tList(&pl);
            free_Buffer(&com);
            break;
        }
        free_Buffer(&com);

        cc = send_http_header(wofd, pl, ON);
        if (cc<len && state) {
            Buffer buf = make_Buffer(RECVBUFSZ);
            cc = recv_http_content(bofd, &buf, len-cc, wtm, NULL, &state);
            if (cc<=0) {
                del_tList(&pl);
                break;
            }

            tcp_send_Buffer(wofd, &buf);
            free_Buffer(&buf);
        }
        del_tList(&pl);

        cc = www2browser_relay(bofd, wofd, btm, wtm, keep);
        if (cc<=0) break;

        ready = recv_wait(bofd, btm);
    }

    socket_close(wofd);

    return;
}


/**
Buffer  http_proxy_header_analyze(tList* pl, Buffer* server, unsigned short* sport, int* timeout, int* keep)

ブラウザからのプロキシ用リクエストを解析する．

@param       pl       解析するヘッダ情報の入ったリストへのポインタ
@param[out]  server   接続相手の名前またはIPアドレスが代入される
@param[out]  sport    接続相手のポート番号が代入される．
@param[out]  timeout  ブラウザからの Keep-Alive の値が代入される．
@param[out]  keep     接続を維持するかどうかが代入される．(TRUE:維持する/FALSE:維持しない)

@return ブラウザからのコマンド (GET, POST, CONNECT, ......)
*/
Buffer  http_proxy_header_analyze(tList* pl, Buffer* server, unsigned short* sport, int* timeout, int* keep)
{
    tList*  frst;
    tList*  lst;
    Buffer  cmnd, url, ptcl;
    Buffer  srvdir, bufport;

    cmnd     = init_Buffer();
    srvdir   = init_Buffer();
    *server  = init_Buffer();
    *sport   = 0;
    *timeout = 0;
    *keep    = FALSE;

    frst = strncasecmp_tList(pl, (char*)HDLIST_FIRST_LINE_KEY, 0, 1);
    if (frst!=NULL) {
        cmnd = cawk_Buffer(frst->ldat.val, ' ', 1);
        url  = cawk_Buffer(frst->ldat.val, ' ', 2);
        ptcl = cawk_Buffer(frst->ldat.val, ' ', 3);
        decomp_url(url, NULL, NULL, server, sport, &srvdir);
    }
    else return cmnd;

    if (server->buf==NULL) {
        lst = strncasecmp_tList(pl, (char*)"Host", 0, 1);
        if (lst!=NULL) {
            *server = cawk_Buffer(lst->ldat.val, ':', 1);
            bufport = cawk_Buffer(lst->ldat.val, ':', 2);
            if (bufport.buf!=NULL) *sport = atoi((char*)bufport.buf);
            free_Buffer(&bufport);
        }
    }
    if (*sport==0) *sport = 80;

    lst = strncasecmp_tList(pl, (char*)"Keep-Alive", 0, 1);
    if (lst!=NULL) {
        if (lst->ldat.val.buf!=NULL) *timeout = atoi((char*)(lst->ldat.val.buf));
        del_tList_node(&lst);
    }

    lst = strncasecmp_tList(pl, (char*)"Proxy-Connection", 0, 1);
    if (lst!=NULL) {
        if (lst->ldat.val.buf!=NULL && !strcasecmp((char*)(lst->ldat.val.buf), "keep-alive")) *keep = TRUE;
        del_tList_node(&lst);
    }

    free_Buffer(&(frst->ldat.val));
    copy_Buffer (&cmnd, &(frst->ldat.val));
    cat_s2Buffer(" ", &(frst->ldat.val));
    cat_Buffer  (&srvdir, &(frst->ldat.val));
    cat_s2Buffer(" ", &(frst->ldat.val));
    cat_Buffer  (&ptcl, &(frst->ldat.val));

    free_Buffer(&url);
    free_Buffer(&ptcl);
    free_Buffer(&srvdir);

    return cmnd;
}


/**
int  www2browser_relay(int bofd, int wofd, int btm, int wtm, int keep)

WWW -> Browser の通信をリレーする．

@param  bofd  ブラウザ側のソケット
@param  wofd  WWWサーバ側のソケット
@param  btm   ブラウザとのタイムアウト
@param  wtm   WWWサーバとのタイムアウト
@param  keep  @b TRUE  接続を（可能な限り）維持する
@param  keep  @b FALSE 接続を維持しない．

@retval 0未満 エラー
@retval JBXL_NET_RECV_TIMEOUT タイムアウト
*/
int  www2browser_relay(int bofd, int wofd, int btm, int wtm, int keep)
{
    int    len, cc, cx, sz, tout, state;
    Buffer buf;
    tList* pl;
    tList* lst;

    if (!recv_wait(wofd, wtm*10)) return JBXL_NET_RECV_TIMEOUT;
    cc = recv_http_header(wofd, &pl, &len, wtm, NULL, &state);
    if (cc<=0) {
        if (pl!=NULL) del_tList(&pl);
        return cc;
    }
    if (pl==NULL) return JBXL_NET_RECV_ERROR;

    /*
    DEBUG_MODE {
        PRINT_MESG("[%d] --- Web Proxy Response --\n", getpid());
        print_tList(stderr, pl);
        PRINT_MESG("\n");
    }*/

    lst = strncasecmp_tList(pl, (char*)HDLIST_END_KEY, 0, 1);
    if (lst!=NULL && lst->prev!=NULL) {
        if (keep) {
            char   pxcn[48];
            snprintf(pxcn, 46, "keep-alive, timeout=%d", btm);
            add_tList_node_str(lst->prev, "Proxy-Connection", pxcn);
        }
        else {
            add_tList_node_str(lst->prev, "Proxy-Connection", "close");
        }
    }

    sz = cx = send_http_header(bofd, pl, ON);
    del_tList(&pl);

    if (len>0) {
        buf = make_Buffer(RECVBUFSZ);
        while(sz<len) {
            if (!recv_wait(wofd, wtm)) {
                free_Buffer(&buf);
                return JBXL_NET_RECV_TIMEOUT;
            }
            cc = tcp_recv_Buffer(wofd, &buf);
            if (cc>0) {
                sz += cc;
                cx = tcp_send_Buffer(bofd, &buf);
                if (cx<=0) break;
            }
            else break;
        }

        free_Buffer(&buf);
        if (cc<=0 || (cc>0&&cx<=0)) return 0;
    }

    else if (len==HTTP_HEADER_CHUNKED || len==HTTP_HEADER_CLOSED_SESSION) {
        buf = make_Buffer(RECVBUFSZ);
        while ((tout=recv_wait(wofd, 1))){
            cc = tcp_recv_Buffer(wofd, &buf);
            if (cc>0) {
                sz += cc;
                cx = tcp_send_Buffer(bofd, &buf);
                if (cx<=0) break;
            }
            else break;
        }

        free_Buffer(&buf);
        if (!tout) return JBXL_NET_RECV_TIMEOUT;
        return 0;
    }

    return sz;
}



///////////////////////////////////////////////////////////////////////////////////////////////
// Alternative Tools
//

/**
int  tcp_relay(int sofd, int cofd, int tm)

TCP通信をリレーする．

@param  sofd           クライアント側ソケット
@param  cofd           サーバ側ソケット
@param  tm             タイムアウト時間（sec）

@retval 0以上          転送したバイト数
@retval 0未満          エラー
@retval JBXL_NET_RECV_TIMEOUT タイムアウト
*/
int  tcp_relay(int sofd, int cofd, int tm)
{
    int     ready, cx, cc = JBXL_NET_RECV_TIMEOUT;
    Buffer  buf;

    buf = make_Buffer(RECVBUFSZ);
    if (buf.buf==NULL) return JBXL_MALLOC_ERROR;

    // ready: bit0 (1) = sofd, bit1 (2) = cofd が受信可能
    ready = recv_wait_twin(sofd, cofd, tm);

    while (ready>0) {

        if (ready & 2) {
            cc = tcp_recv_Buffer(cofd, &buf);
            if (cc>0) {
                cx = tcp_send_Buffer(sofd, &buf);
                if (cx<=0) {
                    cc = cx;
                    break;
                }
            }
            else break;
            //memset(buf.buf, 0, cc);
        }

        if (ready & 1) {
            cc = tcp_recv_Buffer(sofd, &buf);
            if (cc>0) {
                cx = tcp_send_Buffer(cofd, &buf);
                if (cx<=0) {
                    cc = cx;
                    break;
                }
            }
            else break;
            //memset(buf.buf, 0, cc);
        }

        ready = recv_wait_twin(sofd, cofd, tm);
    }

    free_Buffer(&buf);

    if (ready==0) return JBXL_NET_RECV_TIMEOUT;     // 受信や送信の失敗で抜けた場合は ready>0 のまま
    return cc;
}


/**
int  get_http_status_num(tList* pl)

HTTPレスポンスの一行目からステータス番号を得る．

@return ステータス番号．レスポンスでない場合，または番号が無い場合は 0
*/
int  get_http_status_num(tList* pl)
{
    int pnum = 0;

    Buffer dat = search_protocol_header(pl, (char*)HDLIST_FIRST_LINE_KEY, 1);
    if (dat.buf!=NULL) {
        if (!strncasecmp((const char*)dat.buf, "HTTP/", 5)) {
            Buffer num = cawk_Buffer(dat, ' ', 2);
            if (num.buf!=NULL) {
                pnum = atoi((const char*)num.buf);
                free_Buffer(&num);
            }
        }
        free_Buffer(&dat);
    }

    return pnum;
}


/**
float  get_http_version_num(tList* pl)

HTTPメッセージの一行目から HTTPのバージョン番号を得る．
レスポンスの場合は 1番目，リクエストの場合は 3番目の項目 (HTTP/x.y) を見る．

@return バージョン番号．項目が無い場合，HTTP/ で始まらない場合，又はバージョン番号が数値でない（有限でない，ロケールに依存しない
        変換ができない場合を含む）場合は 0.0（不明）．NaN は返さない（呼出し側の <=1.0 等の比較で誤らないように）．
*/
float  get_http_version_num(tList* pl)
{
    float ver = 0.0;

    Buffer dat = search_protocol_header(pl, (char*)HDLIST_FIRST_LINE_KEY, 1);
    if (dat.buf!=NULL) {
        if (!strncasecmp((const char*)dat.buf, "HTTP/", 5)) {
            Buffer num = cawk_Buffer(dat, ' ', 1);
            if (num.buf!=NULL) {
                if (!str_to_float_finite((char*)&num.buf[5], &ver)) ver = 0.0;
                free_Buffer(&num);
            }
        }
        else {
            Buffer buf = cawk_Buffer(dat, ' ', 3);          // 項目が無い場合は buf.buf==NULL
            if (buf.buf!=NULL && !strncasecmp((const char*)buf.buf, "HTTP/", 5)) {
                Buffer num = cawk_Buffer(buf, ' ', 1);
                if (num.buf!=NULL) {
                    if (!str_to_float_finite((char*)&num.buf[5], &ver)) ver = 0.0;
                    free_Buffer(&num);
                }
            }
            free_Buffer(&buf);
        }
        free_Buffer(&dat);
    }

    return ver;
}



////////////////////////////////////////////////////////////////////////////////////////////////////////
// Server Side Code  (Junk)
//

int  send_http_res_file(int sofd, char* fname, int mode)
{
    if (fname==NULL) return JBXL_ARGS_ERROR;

    Buffer body = init_Buffer();
    int ret = read_http_file(fname, &body);
    if (ret<0) return ret;

    char header[LBUF];
    const char* connection = (mode==HTTP_CONNECTION_CLOSE || body.vldsz==0) ?
        "Connection: Close\r\n" :
        "Keep-Alive: timeout=1800, max=100\r\nConnection: Keep-Alive\r\n";
    int size = snprintf(header, sizeof(header),
        "HTTP/1.1 200 OK\r\n"
        "Accept-Ranges: bytes\r\n"
        "Pragma: no-cache\r\n"
        "Cache-Control: no-cache\r\n"
        "Content-Length: %d\r\n%s\r\n", body.vldsz, connection);

    ret = send_http_bytes(sofd, (const unsigned char*)header, size);
    if (ret>=0) ret = send_http_bytes(sofd, body.buf, body.vldsz);
    free_Buffer(&body);
    return ret;
}


void  send_http_passwd_req(int sofd)
{
    tcp_send(sofd, (char*)"HTTP/1.1 401 Authorization Required\r\n", 0);
    tcp_send(sofd, (char*)"WWW-Authenticate: Basic realm=\"TTS\"\r\n", 0);
    tcp_send(sofd, (char*)"Pragma: no-cache\r\n", 0);
    tcp_send(sofd, (char*)"Cache-Control: no-cache\r\n", 0);
    tcp_send(sofd, (char*)"Connection: Close\r\n", 0);
    tcp_send(sofd, (char*)"Content-Length: 0\r\n", 0);
    tcp_send(sofd, (char*)"Content-Type: text/html\r\n\r\n", 0);
    
    return;
}

