/** 
@brief   HTTP のヘッダと本文の送受信，ヘッダの解析，簡易 Web プロキシ，TCP の中継
@file
@author  Fumi.Iseki (C)

Content-Length，チャンク形式，接続終了までの 3種類の本文の受信に対応する．圧縮された本文の展開には gz_tool を使用する．

@attention
opensslライブラリが無くても使用できるように https_tool とは分離
*/

#ifdef CPLUSPLUS
    #undef CPLUSPLUS
#endif


#include <limits.h>
#include <errno.h>
#include <time.h>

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
@n              @b OFF: ヘッダリスト内にコンテンツの一部があっても送信しない．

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
    if (buf.buf==NULL) return JBXL_MALLOC_ERROR;
    if (buf.vldsz>0) {
        sz  = tcp_send_Buffer(sofd, &buf);
        if (sz>=0) {
            if (sz<hs) sz = JBXL_NET_SEND_ERROR;        // ヘッダの途中までしか送信できなかった
            else if (mode==ON) sz = sz - hs;
        }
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


/**
int  prepare_http_file_message(tList* pl, const char* fname, Buffer* header, Buffer* body)

ファイルを送信するための HTTP のヘッダと本文を準備する．ヘッダのリストにある Content-Length は，本文の長さに書き換える．

@param[in,out]  pl      ヘッダのリスト
@param          fname   本文のファイル名．NULL なら本文は空にする
@param[out]     header  送信するヘッダ．要 free_Buffer()
@param[in,out]  body    本文．予め init_Buffer() などで初期化しておく．要 free_Buffer()

@retval 0     成功
@retval 負数  エラー（引数の誤り，ファイルの読み込みの失敗，メモリ不足，長さの超過）．body に読み込んだデータが残る場合がある
*/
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


/**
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

@param  data  受信データ．終端文字は不要
@param  len   data の長さ（バイト）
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
受信したデータを呼出し側の fp に全て書き込む．fp が NULL なら何もしない．fflush() と fclose() は呼出し側で行う．

@param  data  書き込むデータ
@param  size  data の長さ（バイト）．0以下なら何もしない
@param  fp    書き込み先．NULL なら何もしない
@retval 0                      成功
@retval JBXL_FILE_WRITE_ERROR  失敗．一部だけ書き込まれている場合もある
*/
int  write_http_file(const unsigned char* data, int size, FILE* fp)
{
    if (fp==NULL || size<=0) return 0;
    if (fwrite(data, 1, (size_t)size, fp)!=(size_t)size) return JBXL_FILE_WRITE_ERROR;
    return 0;
}


/**
int  read_http_header(int sock, void* context, http_chunk_reader reader, tList** pl, int* len, int tm, FILE* fp, int* state, int recv_error)

recv_http_header() と recv_https_header() の共通処理．

ヘッダの終わり（空行）まで受信してから，まとめてリストに分解する．
受信のたびに分解すると，1行が 2回の受信に分かれた場合に，後半が別のヘッダとして登録されてしまうため．
ヘッダの長さ（先頭から空行の直後まで．同時に受信したボディは含めない）が HTTP_HEADER_MAX_SIZE を超える場合はエラーにする．
ちょうど HTTP_HEADER_MAX_SIZE バイトのヘッダは受け付ける．

@param       sock    接続相手へのソケット
@param       context reader に渡すデータ（https の場合は SSL*）．
@param       reader  1回分のデータを受信する関数．
@param[out]  pl      ヘッダ情報のリスト．要 del_tList()．エラーの場合は NULL になる．
@param[out]  len     "Content-Length" の値，または HTTP_HEADER_* の値．recv_http_header() と同じ．
@param       tm      タイムアウト秒数．
@param       fp      NULL でなければ，受信した全てのデータを書き込む．この関数では閉じない．
@param[out]  state   接続中なら TRUE，切断した場合は FALSE．NULL を指定しても良い．
@param  recv_error  受信できなかった場合に返すエラー番号．
@return recv_http_header() と同じ
*/
int  read_http_header(int sock, void* context, http_chunk_reader reader, tList** pl, int* len, int tm, FILE* fp, int* state, int recv_error)
{
    int  cc = 0, sz = 0;
    int  com = HTTP_UNKNOWN_METHOD;
    int  decided = FALSE;
    int  connect = TRUE;

    if (sock<0 || reader==NULL) return JBXL_ARGS_ERROR;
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
        if (write_http_file(mbuf.buf, cc, fp)<0) {
            cc = JBXL_FILE_WRITE_ERROR;
            connect = FALSE;
            break;
        }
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

    // ヘッダが長すぎる，又は fp に書き込めない．受信データは解析せずに（get_protocol_header_list() を呼ばずに）捨てる
    if (cc==JBXL_NET_BUFSZ_ERROR || cc==JBXL_FILE_WRITE_ERROR) {
        free_Buffer(&hbuf);
        if (state!=NULL) *state = FALSE;
        return cc;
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


/// read_http_header() に渡す受信関数．context は使わない．tcp_recv_Buffer_wait() で 1回分のデータを受信する．
static int http_header_read(int sofd, void* context, Buffer* buf, int tm)
{
    UNUSED(context);
    return tcp_recv_Buffer_wait(sofd, buf, tm);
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
                    受信データが HTTP でないなら @b HTTP_HEADER_NOT_HTTP (0未満)．
@param       tm     タイムアウト秒数．
@param       fp     受信した全てのデータを保存するためのファイルポインタ．NULLの場合は保存しない．
@param[out]  state  サーバとの接続状態．接続中なら TRUE．切断した場合は FALSE．NULLを指定しても良い．

@retval 0以上  受信した全バイト数
@retval 0      正常切断
@retval JBXL_NET_RECV_ERROR   受信エラー
@retval JBXL_NET_BUFSZ_ERROR  ヘッダ（空行の直後まで）が HTTP_HEADER_MAX_SIZE バイトを超える
@retval JBXL_MALLOC_ERROR     メモリ不足
@retval JBXL_FILE_WRITE_ERROR fp への書込みに失敗した．*pl は NULL になる
@retval JBXL_ARGS_ERROR       無効な sofdを指定した または len にNULL を指定した

@attention fp は呼出し側のもので，この関数は閉じない．fp にはバッファがあるので，この関数が成功しても，ディスクへの書込みが
           成功したとは限らない．呼出し側で fflush() 又は fclose() の戻り値を調べること．書込みに失敗した場合，fp には
           途中までのデータが残る．
*/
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
                JBXL_FILE_WRITE_ERROR: fp への書込みに失敗した（以降の通信は続けられない．buf には，それまでに受信したデータが入っている）．
                メモリ不足と書込みの失敗の場合は，通信を続けられないので，*stateを FALSE にする．

@attention fp は呼出し側のもので，この関数は閉じない．fp にはバッファがあるので，この関数が成功しても，ディスクへの書込みが
           成功したとは限らない．呼出し側で fflush() 又は fclose() の戻り値を調べること．書込みに失敗した場合，fp には
           途中までのデータが残る．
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
        cc = tcp_recv_Buffer_wait(sofd, &rcv, tm);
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


/// read_http_chunks() に渡す受信関数．context は使わない．tcp_recv_Buffer_wait() で 1回分のデータを受信する．
static int http_chunk_read(int sofd, void* context, Buffer* buf, int tm)
{
    UNUSED(context);
    return tcp_recv_Buffer_wait(sofd, buf, tm);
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
@retval 0未満   エラー．JBXL_FILE_WRITE_ERROR: fp への書込みに失敗した（以降の通信は続けられない．buf には，それまでに受信したデータが入っている）．

@attention fp は呼出し側のもので，この関数は閉じない．fp にはバッファがあるので，この関数が成功しても，ディスクへの書込みが
           成功したとは限らない．呼出し側で fflush() 又は fclose() の戻り値を調べること．書込みに失敗した場合，fp には
           途中までのデータが残る．
*/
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
@retval JBXL_FILE_WRITE_ERROR   fp への書込みに失敗した．buf には，それまでに受信したデータが入っている．
@retval 0未満   エラー．JBXL_ARGS_ERROR: bufが NULL，JBXL_MALLOC_ERROR: メモリ不足，
                JBXL_NET_RECV_TIMEOUT: タイムアウト．

@attention fp は呼出し側のもので，この関数は閉じない．fp にはバッファがあるので，この関数が成功しても，ディスクへの書込みが
           成功したとは限らない．呼出し側で fflush() 又は fclose() の戻り値を調べること．書込みに失敗した場合，fp には
           途中までのデータが残る．
*/
int  recv_http_closed(int sofd, Buffer* buf, int tm, FILE* fp)
{
    int cc, sz, tout;
    Buffer rcv;

    if (buf==NULL) return JBXL_ARGS_ERROR;
    sz = buf->vldsz>0 ? buf->vldsz : 0;
    if (write_http_file(buf->buf, sz, fp)<0) return JBXL_FILE_WRITE_ERROR;      // ヘッダと一緒に受信した分

    rcv = make_Buffer(RECVBUFSZ);
    if (rcv.buf==NULL) return JBXL_MALLOC_ERROR;
    while ((tout=recv_wait(sofd, tm))){
        cc = tcp_recv_Buffer(sofd, &rcv);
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
書き込みに失敗した場合，fname には途中までのデータが残ることがある（削除しない）．正しいファイルとして使わないこと．
*/
int  recv_http_file(int sofd, tList** pl, const char* fname, const char* wdir, int tsecond, int* hdonly, int* state)
{
    return recv_http_file_core(sofd, pl, fname, NULL, wdir, tsecond, hdonly, state);
}


/**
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


/**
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
@retval JBXL_FILE_WRITE_ERROR  作業ファイルへの書き込みに失敗した．作業ファイルは削除され，*recvfn は NULL になる．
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
        if (cc==JBXL_FILE_WRITE_ERROR) return cc;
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

/**
受信データ data の先頭のメソッド（または応答の "HTTP/"）を調べ，HTTP_*_METHOD の番号を返す．該当しない場合は HTTP_UNKNOWN_METHOD．

@param  data  HTTPメッセージの先頭．メソッド名と，その長さ分だけを比較する
@return メソッド番号 (HTTP_..._METHOD)．一致するものが無い場合は HTTP_UNKNOWN_METHOD
*/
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

@param  pl  プロトコルヘッダのリスト
@return メソッド番号 (HTTP_..._METHOD)．リストが NULL または先頭行が無い場合は HTTP_UNKNOWN_METHOD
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

@param[in,out] pl     プロトコルヘッダのリスト．NULL なら何もしない
@param         hname  ホスト名．NULL なら何もしない
@param         hport  ポート番号．常に付加する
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

@param  fp  出力先．NULL の場合は標準エラー出力
@param  pp  表示するリスト．Content-Type が image で始まる場合，コンテンツは 16進で表示する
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


/**
int read_http_body_length(tList* list, int* length)

ヘッダのリストから本文の長さの示し方を調べる．複数の Transfer-Encoding，値の違う複数の Content-Length，両方の指定など，
解釈が分かれるヘッダはエラーにする．

@param       list    ヘッダのリスト
@param[out]  length  本文の長さ．チャンク形式なら HTTP_HEADER_CHUNKED，長さが示されていなければ HTTP_HEADER_UNKNOWN_LEN

@retval 0                    成功
@retval JBXL_NET_RECV_ERROR  ヘッダの形式の間違い．*length は変更しない
*/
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


/// Returns -2 when the size line is incomplete, and -1 when invalid.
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


/**
int read_http_chunks(int sock, void* context, http_chunk_reader read_chunk, Buffer* buf, int tm, FILE* fp, int* state)

recv_http_chunked() と recv_https_chunked() の共通処理．

@param          sock        接続相手へのソケット
@param          context     read_chunk に渡すデータ（https の場合は SSL*）
@param          read_chunk  1回分のデータを受信する関数
@param[in,out]  buf         既に受信した本文を入れて渡す．戻る時には，チャンクの長さなどを除いた本文が入る
@param          tm          タイムアウト秒数
@param          fp          NULL でなければ，本文を書き込む．この関数では閉じない
@param[out]     state       接続中なら TRUE，切断した場合は FALSE．NULL を指定しても良い
@return recv_http_chunked() と同じ
*/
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
                    if (write_http_file(buf->buf, total, fp)<0) {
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

<code>*hdsz + ck + *tlsz</code> が全データサイズ

@param      ptr   チャンクの先頭．'\0' で終わる文字列であること
@param[out] hdsz  チャンクの大きさの行の長さ（バイト．CR LF を含む）の格納先．NULL も可
@param[out] tlsz  データの後の CR LF の長さ（2．無い場合は 0）の格納先．NULL も可
@return チャンクのデータの大きさ（バイト）．ptr が NULL，または形式が不正か途中までの場合は -1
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
/**
HTTP のヘッダ用の日時の文字列 ("Sun, 06 Nov 1994 08:49:37 GMT" など) を作る．

時差の表記は環境の strftime() の %Z に依存する．
@param  date  変換する時刻
@return 文字列．要 free()．失敗した場合は NULL
*/
char*  get_http_header_date(time_t date) 
{
    char* buf = get_gmt_timestamp(date, "%a, %d %b %Y %H:%M:%S %Z");

    return buf;
}



///////////////////////////////////////////////////////////////////////////////////////////////////
// HTTP Simple Proxy
//

/**
static long long  _proxy_msec(void)

単調時計の現在値（ミリ秒）．取得できない場合は -1 を返す．
*/
static long long  _proxy_msec(void)
{
#ifdef WIN32
    return (long long)GetTickCount64();
#else
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts)!=0) return -1;
    return (long long)ts.tv_sec*1000 + ts.tv_nsec/1000000;
#endif
}


/**
static int  _send_all(int sock, unsigned char* data, int size, int tm)

size バイトを全て送信する．send() が一部だけを送信した場合は，残りを続けて送信する．

@param  sock  ソケット記述子
@param  data  送信するデータ
@param  size  data の長さ（バイト）
@param  tm  1バイトも送信できない状態が続いてよい時間（秒）．送信が進むたびに測り直す．全体の期限ではない．
            シグナルによる中断や，送信できなかったための再試行では測り直さない．

@retval 0以上                 送信したバイト数（size と同じ）
@retval JBXL_ARGS_ERROR       引数が不正
@retval JBXL_NET_SEND_ERROR   送信失敗．タイムアウトを含む．途中まで送信している場合もある

@attention Windows では，ブロックモードのソケットの send() の中で待つことがあるので，時間は厳密には守れない．
*/
static int  _send_all(int sock, unsigned char* data, int size, int tm)
{
    int cc, nd, len, sz = 0, retry = FALSE;
    long long now, last, rest;
    struct pollfd fds[1];

    if (sock<0 || data==NULL || size<0) return JBXL_ARGS_ERROR;
    if (tm<0) tm = 0;

    last = _proxy_msec();                               // 最後に送信が進んだ時刻
    if (last<0) return JBXL_NET_SEND_ERROR;

    while (sz<size) {
        now = _proxy_msec();
        if (now<0) return JBXL_NET_SEND_ERROR;
        rest = last + (long long)tm*1000 - now;
        if (rest<=0) {
            if (retry) return JBXL_NET_SEND_ERROR;      // 進まないまま時間切れ
            rest = 0;
        }
        if (rest>INT_MAX) rest = INT_MAX;

        memset(fds, 0, sizeof(fds));
        fds[0].events = POLLOUT;
#ifdef WIN32
        fds[0].fd = (SOCKET)sock;
        nd = WSAPoll(fds, 1, (int)rest);
#else
        fds[0].fd = sock;
        nd = poll(fds, 1, (int)rest);
        if (nd<0 && errno==EINTR) {
            retry = TRUE;
            continue;
        }
#endif
        if (nd<=0 || (fds[0].revents & POLLNVAL)) return JBXL_NET_SEND_ERROR;

        len = Min(size - sz, 16384);                    // 小さく分けて，send() の中で長く待たないようにする
#ifdef WIN32
        cc  = tcp_send(sock, (char*)data + sz, len);
#else
        {
            int flags = 0;
    #ifdef MSG_DONTWAIT
            flags |= MSG_DONTWAIT;
    #endif
    #ifdef MSG_NOSIGNAL
            flags |= MSG_NOSIGNAL;                      // 相手が切断していても SIGPIPE で終了しないようにする
    #endif
            cc = (int)send(sock, (char*)data + sz, len, flags);
            if (cc<0 && (errno==EAGAIN || errno==EWOULDBLOCK || errno==EINTR)) {
                if (errno!=EINTR) poll(NULL, 0, 10);    // 書込み可能なのに送信できない．空回りを防ぐ
                retry = TRUE;
                continue;
            }
        }
#endif
        if (cc<=0) return JBXL_NET_SEND_ERROR;
        sz += cc;
        retry = FALSE;
        last  = _proxy_msec();
        if (last<0) return JBXL_NET_SEND_ERROR;
    }
    return sz;
}


#define  PROXY_LINE_MIDDLE   0       ///< 行の途中
#define  PROXY_LINE_TOP      1       ///< 行の先頭（LF の直後）
#define  PROXY_LINE_TOP_CR   2       ///< 行の先頭の CR の直後
#define  PROXY_LINE_END      3       ///< 終わり（空行）が見つかった


/**
プロキシの接続の片側．受信したデータのうち，まだ使っていない分（次のメッセージの先頭など）を保持する．
*/
typedef struct _proxy_conn
{
    int    sock;
    Buffer buf;                 ///< 受信したデータ
    int    pos;                 ///< buf の中の，まだ使っていないデータの位置
    int    line;                ///< ヘッダの終わりを探す状態．PROXY_LINE_*
    int    last;                ///< 直前の文字
    int    strict;              ///< TRUE: 行末は CR LF だけを認める（チャンク形式のトレーラ）．FALSE: LF だけでもよい
} proxy_conn;


static int  _proxy_rest(proxy_conn* conn)
{
    return conn->buf.vldsz>conn->pos ? conn->buf.vldsz - conn->pos : 0;
}


/**
まだ使っていないデータが無ければ受信する．

@retval 1以上  まだ使っていないデータのバイト数
@retval 0      切断
@retval 0未満  エラー，タイムアウト
*/
static int  _proxy_fill(proxy_conn* conn, int tm)
{
    int cc = _proxy_rest(conn);
    if (cc>0) return cc;

    conn->pos = 0;
    cc = tcp_recv_Buffer_wait(conn->sock, &conn->buf, tm);
    if (cc<=0) conn->buf.vldsz = 0;
    return cc;
}


/**
read_http_header() 用の受信関数．ヘッダの終わり（空行．find_http_header_end() と同じ）までを渡し，その後のデータは conn に残す．

リストに分解すると，NUL より後や行の区切り方の情報が失われるので，使えない文字（NUL 等の制御文字と，LF が続かない CR）は
ここで調べてエラーにする．
*/
static int  _proxy_header_read(int sock, void* context, Buffer* buf, int tm)
{
    proxy_conn* conn = (proxy_conn*)context;
    unsigned char* data;
    int cc, n = 0;

    UNUSED(sock);
    cc = _proxy_fill(conn, tm);
    if (cc<=0) return cc;

    data = conn->buf.buf + conn->pos;
    while (n<cc && conn->line!=PROXY_LINE_END) {
        unsigned char c = data[n++];

        if ((c<0x20 && c!='\t' && c!='\r' && c!='\n') || c==0x7f) return JBXL_NET_RECV_ERROR;
        if (conn->last=='\r' && c!='\n') return JBXL_NET_RECV_ERROR;
        if (conn->strict && c=='\n' && conn->last!='\r') return JBXL_NET_RECV_ERROR;

        if (c=='\n') conn->line = conn->line==PROXY_LINE_MIDDLE ? PROXY_LINE_TOP : PROXY_LINE_END;
        else         conn->line = (c=='\r' && conn->line==PROXY_LINE_TOP) ? PROXY_LINE_TOP_CR : PROXY_LINE_MIDDLE;
        conn->last = c;
    }

    clear_Buffer(buf);
    if (cat_b2Buffer(data, buf, n)<0) return JBXL_MALLOC_ERROR;
    conn->pos += n;
    return n;
}


/// フィールド名に使える文字だけの，長さ len の文字列か
static int  _proxy_is_token(const char* str, int len)
{
    int i;

    for (i=0; i<len; i++) {
        char c = str[i];
        if (!(c>='0' && c<='9') && !(c>='A' && c<='Z') && !(c>='a' && c<='z') && (c=='\0' || strchr("!#$%&'*+-.^_`|~", c)==NULL)) return FALSE;
    }
    return len>0 ? TRUE : FALSE;
}


/// 長さ len の文字列 str が，NULL で終わる表 names の中にあるか（大文字小文字は区別しない）
static int  _proxy_in_table(const char* str, int len, const char* const* names)
{
    for (; *names!=NULL; names++) {
        if ((int)strlen(*names)==len && !strncasecmp(str, *names, len)) return TRUE;
    }
    return FALSE;
}


/**
comma 区切りのリスト list から，次の要素を取り出す．前後の空白は除く．空の要素は飛ばす．

@param         list 調べるリスト（文字列）
@param[in,out] pos  調べる位置．次の要素の位置に変わる
@param[out]    len  要素の長さ
@return 要素の先頭．無ければ NULL
*/
static const char*  _proxy_next_option(const char* list, int* pos, int* len)
{
    while (list[*pos]!='\0') {
        int s, e;
        while (list[*pos]==' ' || list[*pos]=='\t' || list[*pos]==',') (*pos)++;
        s = *pos;
        while (list[*pos]!='\0' && list[*pos]!=',') (*pos)++;
        e = *pos;
        while (e>s && (list[e-1]==' ' || list[e-1]=='\t')) e--;
        if (e>s) {
            *len = e - s;
            return list + s;
        }
    }
    return NULL;
}


/// comma 区切りのリスト list に，長さ namelen の name があるか（大文字小文字は区別しない）
static int  _proxy_has_option(const char* list, const char* name, int namelen)
{
    int pos = 0, len;
    const char* opt;

    while ((opt=_proxy_next_option(list, &pos, &len))!=NULL) {
        if (namelen==len && !strncasecmp(opt, name, len)) return TRUE;
    }
    return FALSE;
}


/// メッセージの意味や本文の区切りに必要なので，Connection で指定されても取り除けないフィールド
static const char* const proxy_essential_fields[] = {
    "Content-Length", "Transfer-Encoding", "Host", "Content-Type", "Content-Encoding", "Content-Range", NULL
};

/// 接続ごとの制御用のフィールド．次の接続には渡さない
static const char* const proxy_hop_fields[] = {
    "Connection", "Proxy-Connection", "Keep-Alive", "Upgrade", NULL
};

/// トレーラに書いてはいけないフィールド（上の 2つの表の他に）
static const char* const proxy_no_trailer_fields[] = {
    "Trailer", "TE", "Expect", "Authorization", "Proxy-Authorization", "WWW-Authenticate", "Proxy-Authenticate", "Set-Cookie", "Cookie", "Location", NULL
};


/**
Connection と Proxy-Connection の値を全てつないだ（comma 区切り）リストを返す．要 free_Buffer()

値に間違いがある場合や，Connection で取り除けないフィールドが指定されている場合は，buf==NULL を返す．
*/
static Buffer  _proxy_connection_options(tList* pl)
{
    Buffer opts = make_Buffer(LBUF);
    tList* lp;
    int    pos = 0, len;
    const char* opt;

    if (opts.buf==NULL) return opts;
    for (lp=pl; lp!=NULL; lp=lp->next) {
        const char* key = (const char*)lp->ldat.key.buf;
        if (key==NULL || (strcasecmp(key, "Connection") && strcasecmp(key, "Proxy-Connection"))) continue;
        if (lp->ldat.val.buf==NULL) continue;
        if (cat_Buffer(&lp->ldat.val, &opts)<0 || cat_s2Buffer(",", &opts)<0) {
            free_Buffer(&opts);
            return opts;
        }
    }

    while ((opt=_proxy_next_option((char*)opts.buf, &pos, &len))!=NULL) {
        // "keep-alive, timeout=5" のような，古い書き方の引数（= を含むもの）は無視する
        int i = 0;
        while (i<len && opt[i]!='=') i++;
        if (!_proxy_is_token(opt, i) || (i==len && _proxy_in_table(opt, len, proxy_essential_fields))) {
            free_Buffer(&opts);
            return opts;
        }
    }
    return opts;
}


/// name のフィールドを全て取り除く
static void  _proxy_del_field(tList* pl, const char* name)
{
    tList* lp = pl->next;               // 先頭は最初の行

    while (lp!=NULL) {
        tList* next = lp->next;
        if (lp->ldat.key.buf!=NULL && !strcasecmp((char*)lp->ldat.key.buf, name)) del_tList_node(&lp);
        lp = next;
    }
}


/// 接続ごとの制御用のフィールドと，opts（Connection の値）で指定されたフィールドを全て取り除く
static void  _proxy_del_hop_fields(tList* pl, const char* opts)
{
    tList* lp = pl->next;

    while (lp!=NULL) {
        tList* next = lp->next;
        const char* key = (const char*)lp->ldat.key.buf;
        if (key!=NULL && strcmp(key, HDLIST_END_KEY) &&
            (_proxy_in_table(key, (int)strlen(key), proxy_hop_fields) || _proxy_has_option(opts, key, (int)strlen(key)))) del_tList_node(&lp);
        lp = next;
    }
}


/// ヘッダの最後にフィールドを加える
static int  _proxy_add_field(tList* pl, const char* name, const char* value)
{
    tList* lst = strncasecmp_tList(pl, (char*)HDLIST_END_KEY, 0, 1);

    if (lst==NULL || lst->prev==NULL) return JBXL_ERROR;
    return add_tList_node_str(lst->prev, name, value)!=NULL ? JBXL_NORMAL : JBXL_MALLOC_ERROR;
}


/**
中継してよいヘッダかどうかを調べる．

フィールド名に使えない文字（空白，改行等）がある場合は，接続先がこのプロキシと違う解釈（別の Content-Length 等）をする可能性が
あるので中継しない．値が複数行に分かれているもの（廃止された書き方）も同じ．ヘッダのリストの制御用のキーと同じ名前のフィールドも，
リストの処理を誤らせるので中継しない．
*/
static int  _proxy_check_header(tList* pl)
{
    tList* lp;

    if (pl==NULL || pl->ldat.key.buf==NULL || strcmp((char*)pl->ldat.key.buf, HDLIST_FIRST_LINE_KEY)) return FALSE;

    for (lp=pl; lp!=NULL; lp=lp->next) {
        const char* key = (const char*)lp->ldat.key.buf;

        if (key==NULL) return FALSE;
        if (lp==pl) continue;
        if (!strcmp(key, HDLIST_END_KEY)) return lp->next==NULL ? TRUE : FALSE;
        if (!strcmp(key, HDLIST_FIRST_LINE_KEY) || !strcmp(key, HDLIST_CONTENTS_KEY) || !strcmp(key, HDLIST_CONTINUE)) return FALSE;
        if (!_proxy_is_token(key, (int)strlen(key))) return FALSE;
    }
    return FALSE;                                       // ヘッダの終わりが無い
}


/**
HTTP のヘッダを受信する．ヘッダの後のデータは conn に残す．

@retval 1以上  ヘッダの長さ．要 del_tList(pl)
@retval 0      切断．*pl は NULL
@retval 0未満  エラー．中継できないヘッダの場合を含む．*pl は NULL
*/
static int  _proxy_recv_header(proxy_conn* conn, tList** pl, int* len, int tm)
{
    int cc;

    *pl = NULL;
    conn->line   = PROXY_LINE_MIDDLE;
    conn->last   = 0;
    conn->strict = FALSE;
    cc = read_http_header(conn->sock, conn, _proxy_header_read, pl, len, tm, NULL, NULL, JBXL_NET_RECV_ERROR);
    if (cc>0 && (*len==HTTP_HEADER_NOT_HTTP || !_proxy_check_header(*pl))) cc = JBXL_NET_RECV_ERROR;
    if (cc<=0) del_tList(pl);
    return cc;
}


/**
ヘッダを全て送信する．

@retval 1以上  送信したバイト数
@retval 0未満  エラー
*/
static int  _proxy_send_header(int sock, tList* pl, int tm)
{
    int    cc, hs = 0;
    Buffer buf;

    buf = restore_protocol_header(pl, (char*)": ", OFF, &hs);
    if (buf.buf==NULL) return JBXL_MALLOC_ERROR;
    if (hs<=0 || hs!=buf.vldsz || hs>buf.bufsz) cc = JBXL_ERROR;
    else cc = _send_all(sock, buf.buf, hs, tm);
    free_Buffer(&buf);
    return cc;
}


/**
static int  _proxy_relay_body(proxy_conn* conn, int sock, int len, int rtm, int stm)

本文を conn から sock へ中継する．本文の後のデータは conn に残す．

@param  conn  受信する側の接続
@param  sock  送信する側のソケット
@param  len  本文の長さ．負の場合は，切断されるまで中継する．
@param  rtm  受信のタイムアウト（秒）
@param  stm  送信のタイムアウト（秒）

@retval 0以上  中継したバイト数（INT_MAX を超える場合は INT_MAX）
@retval 0未満  エラー．本文が len に足りないまま切断された場合を含む．
*/
static int  _proxy_relay_body(proxy_conn* conn, int sock, int len, int rtm, int stm)
{
    int cc, cx, sz = 0;

    while (len<0 || sz<len) {
        cc = _proxy_fill(conn, rtm);
        if (cc==0) return len<0 ? sz : JBXL_NET_RECV_ERROR;
        if (cc<0)  return cc;
        if (len>=0) cc = Min(cc, len - sz);
        cx = _send_all(sock, conn->buf.buf + conn->pos, cc, stm);
        if (cx<0) return cx;
        conn->pos += cc;
        sz = sz>INT_MAX-cc ? INT_MAX : sz + cc;
    }
    return sz;
}


/**
チャンク形式のトレーラ（空行まで）を受信し，検査してから中継する．トレーラが無い場合は空行だけを中継する．

@param  conn  受信する側の接続
@param  sock  送信する側のソケット
@param  rtm  受信のタイムアウト（秒）
@param  stm  送信のタイムアウト（秒）
@param  opts  応答のヘッダの Connection の値．ここで指定されたフィールドは，この接続だけのものなので，トレーラにあればエラーにする．

@retval 1以上  中継したバイト数
@retval 0未満  エラー．形式の間違い，トレーラに書いてはいけないフィールド，長すぎる場合を含む．この場合は何も中継しない．
*/
static int  _proxy_relay_trailer(proxy_conn* conn, int sock, int rtm, int stm, const char* opts)
{
    int    cc = 0, pos = 0;
    Buffer buf = make_Buffer(LBUF);
    Buffer rcv = make_Buffer(RECVBUFSZ);

    if (buf.buf==NULL || rcv.buf==NULL) cc = JBXL_MALLOC_ERROR;

    conn->line   = PROXY_LINE_TOP;
    conn->last   = 0;
    conn->strict = TRUE;
    while (cc>=0 && conn->line!=PROXY_LINE_END) {
        cc = _proxy_header_read(conn->sock, conn, &rcv, rtm);
        if (cc==0) cc = JBXL_NET_RECV_ERROR;            // 途中で切断された
        if (cc>0 && cat_Buffer(&rcv, &buf)<0) cc = JBXL_MALLOC_ERROR;
        if (cc>0 && buf.vldsz>HTTP_HEADER_MAX_SIZE) cc = JBXL_NET_BUFSZ_ERROR;
    }
    free_Buffer(&rcv);

    // 各行は name: value CR LF．最後は CR LF だけ
    while (cc>=0 && pos<buf.vldsz-2) {
        const char* line = (const char*)buf.buf + pos;
        int n = 0;
        while (line[n]!=':' && line[n]!='\n') n++;
        if (line[n]!=':' || !_proxy_is_token(line, n) || _proxy_in_table(line, n, proxy_essential_fields) ||
            _proxy_in_table(line, n, proxy_hop_fields) || _proxy_in_table(line, n, proxy_no_trailer_fields) ||
            _proxy_has_option(opts, line, n)) cc = JBXL_NET_RECV_ERROR;
        while (line[n]!='\n') n++;
        pos += n + 1;
    }

    if (cc>=0) cc = _send_all(sock, buf.buf, buf.vldsz, stm);
    free_Buffer(&buf);
    return cc;
}


/**
static int  _proxy_relay_chunked(proxy_conn* conn, int sock, int rtm, int stm, const char* opts)

チャンク形式の本文を，終わり（長さ 0 のチャンクとトレーラの後の空行）まで，そのままの形で中継する．
トレーラは，検査してからまとめて中継する．

@param  conn  受信する側の接続
@param  sock  送信する側のソケット
@param  rtm  受信のタイムアウト（秒）
@param  stm  送信のタイムアウト（秒）
@param  opts  応答のヘッダの Connection の値．トレーラの検査に使う．

@retval 0以上  中継したバイト数（INT_MAX を超える場合は INT_MAX）
@retval 0未満  エラー．形式の間違い，途中での切断を含む．
*/
static int  _proxy_relay_chunked(proxy_conn* conn, int sock, int rtm, int stm, const char* opts)
{
    enum { CHUNK_SIZE, CHUNK_DATA, CHUNK_CR, CHUNK_LF, CHUNK_TRAILER };
    int  st = CHUNK_SIZE, rest = 0, sz = 0;
    int  cc, cx, n, ln = 0, hdsz;
    unsigned char line[LBUF];           // チャンクの長さの行
    unsigned char* data;

    while (st!=CHUNK_TRAILER) {
        cc = _proxy_fill(conn, rtm);
        if (cc==0) return JBXL_NET_RECV_ERROR;
        if (cc<0)  return cc;
        data = conn->buf.buf + conn->pos;

        n = 0;
        while (n<cc && st!=CHUNK_TRAILER) {
            if (st==CHUNK_DATA) {
                int skip = Min(rest, cc - n);
                n    += skip;
                rest -= skip;
                if (rest==0) st = CHUNK_CR;
                continue;
            }

            unsigned char c = data[n++];
            if (st==CHUNK_SIZE) {
                if (ln>=LBUF || (c<0x20 && c!='\t' && c!='\r' && c!='\n') || c==0x7f) return JBXL_NET_RECV_ERROR;
                line[ln++] = c;
                if (c=='\n') {
                    rest = http_chunk_size(line, ln, &hdsz);
                    if (rest<0 || hdsz!=ln) return JBXL_NET_RECV_ERROR;
                    st = rest>0 ? CHUNK_DATA : CHUNK_TRAILER;
                    ln = 0;
                }
            }
            else if (st==CHUNK_CR) {
                if (c!='\r') return JBXL_NET_RECV_ERROR;
                st = CHUNK_LF;
            }
            else {                      // CHUNK_LF
                if (c!='\n') return JBXL_NET_RECV_ERROR;
                st = CHUNK_SIZE;
            }
        }

        cx = _send_all(sock, data, n, stm);
        if (cx<0) return cx;
        conn->pos += n;
        sz = sz>INT_MAX-n ? INT_MAX : sz + n;
    }

    cx = _proxy_relay_trailer(conn, sock, rtm, stm, opts);
    if (cx<0) return cx;
    return sz>INT_MAX-cx ? INT_MAX : sz + cx;
}


/**
static int  _proxy_relay_response(proxy_conn* www, int bofd, int btm, int wtm, int* keep, int method)

WWWサーバの応答を 1つ（1xx の暫定応答を含む）ブラウザへ中継する．

@param          www     WWWサーバとの接続
@param          bofd    ブラウザへのソケット
@param          btm     ブラウザへの送信のタイムアウト（秒）
@param          wtm     WWWサーバからの受信のタイムアウト（秒）
@param[in,out]  keep    TRUE: 接続を維持したい．応答の終わりを切断でしか示せない場合は FALSE に変える．
@param          method  ブラウザからの要求のメソッド．HEAD の応答には本文が無い．

@retval 0以上  中継した本文のバイト数
@retval 0未満  エラー．ブラウザへ途中まで送信している場合があるので，接続を維持しないこと．
*/
static int  _proxy_relay_response(proxy_conn* www, int bofd, int btm, int wtm, int* keep, int method)
{
    int    cc, len, status, interim = 0;
    tList* pl;
    Buffer opts;

    for (;;) {
        if (_proxy_rest(www)==0 && !recv_wait(www->sock, Min(wtm, INT_MAX/10)*10)) return JBXL_NET_RECV_TIMEOUT;
        cc = _proxy_recv_header(www, &pl, &len, wtm);
        if (cc==0) return JBXL_NET_RECV_ERROR;          // 応答が無い
        if (cc<0)  return cc;

        /*
        DEBUG_MODE {
            PRINT_MESG("[%d] --- Web Proxy Response --\n", getpid());
            print_tList(stderr, pl);
            PRINT_MESG("\n");
        }*/

        // WWWサーバとの接続の制御情報は，ブラウザへ渡さない
        opts = _proxy_connection_options(pl);
        if (opts.buf==NULL) {
            del_tList(&pl);
            return JBXL_NET_RECV_ERROR;
        }
        _proxy_del_hop_fields(pl, (char*)opts.buf);

        status = pl->ldat.id==HTTP_RESPONSE_METHOD ? get_http_status_num(pl) : 0;
        if (status<200 || status==204) {                // 本文が無く，長さを示すフィールドも使えない
            _proxy_del_field(pl, "Content-Length");
            _proxy_del_field(pl, "Transfer-Encoding");
        }
        if (status>=200 && status<=999) break;          // opts は，トレーラの検査にも使う
        free_Buffer(&opts);

        // 暫定応答．本文は無く，続いて最終応答が来る．101 (プロトコルの切替え) には対応しない
        if (status<100 || status==101 || status>999 || ++interim>16) cc = JBXL_NET_RECV_ERROR;
        else cc = _proxy_send_header(bofd, pl, btm);
        del_tList(&pl);
        if (cc<0) return cc;
    }

    if (method==HTTP_HEAD_METHOD || status==204 || status==304) len = 0;        // Content-Length 等があっても本文は無い
    if (len<0 && len!=HTTP_HEADER_CHUNKED) *keep = FALSE;                       // 本文の終わりは切断で示される

    // ブラウザとの接続の制御情報．Proxy-Connection は古いブラウザのためのもので，意味は Connection と同じ
    cc = _proxy_add_field(pl, "Connection", *keep ? "keep-alive" : "close");
    if (cc>=0) {
        char pxcn[48] = "close";
        if (*keep) snprintf(pxcn, 46, "keep-alive, timeout=%d", btm);
        cc = _proxy_add_field(pl, "Proxy-Connection", pxcn);
    }

    if (cc>=0) cc = _proxy_send_header(bofd, pl, btm);
    del_tList(&pl);
    if (cc>=0) {
        if (len==HTTP_HEADER_CHUNKED) cc = _proxy_relay_chunked(www, bofd, wtm, btm, (char*)opts.buf);
        else                          cc = _proxy_relay_body(www, bofd, len, wtm, btm);
    }
    free_Buffer(&opts);
    return cc;
}


/**
void  simple_web_proxy(int bofd, char* myip, int tmout)

簡易WEBプロキシ．WWW通信をリレーする．

全てのHTTPプロトコルをサポートしている訳ではない．チャンク形式の要求，Expect ヘッダ，プロトコルの切替え (101) には対応しない．
ブラウザとの接続は，HTTP/1.1 の要求で Proxy-Connection: keep-alive が指定され，終了 (close) の指定が無い場合だけ維持する．
WWWサーバとの接続は要求ごとに閉じる．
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
    int    len, cc, method, last;
    int    btm, wtm, keep, ready;
    char*  ipa;
    tList* pl;
    proxy_conn bws, www;        // ブラウザ側，WWWサーバ側．www.sock の負数は未接続（0 は有効なソケット記述子）

    unsigned short sport = 0;
    Buffer  server, com, opts;

    //DEBUG_MODE PRINT_MESG("[%d] SIMPLE_WEB_PROXY: Start Simple WEB Proxy.\n", (int)getpid());

    //init_rand();
    if (tmout<0) tmout = HTTP_PROXY_TIMEOUT;
    btm = wtm = tmout;
    keep = TRUE;

    memset(&bws, 0, sizeof(bws));
    memset(&www, 0, sizeof(www));
    bws.sock = bofd;
    www.sock = -1;
    bws.buf  = make_Buffer(RECVBUFSZ);
    www.buf  = make_Buffer(RECVBUFSZ);
    if (bws.buf.buf==NULL || www.buf.buf==NULL) {
        free_Buffer(&bws.buf);
        free_Buffer(&www.buf);
        return;
    }

    ready = recv_wait(bofd, Min(btm, INT_MAX/10)*10);

    while (ready && keep) {
        cc = _proxy_recv_header(&bws, &pl, &len, tmout);
        if (cc<=0) break;

        /*
        DEBUG_MODE {
            PRINT_MESG("[%d] --- Web Proxy Request ---\n", getpid());
            print_tList(stderr, pl);
            PRINT_MESG("\n");
        }*/

        // チャンク形式の要求には対応しない．何も中継せずに終わる
        method = pl->ldat.id;
        if (method==HTTP_RESPONSE_METHOD || len==HTTP_HEADER_CHUNKED || (method==HTTP_CONNECT_METHOD && len>0)) {
            del_tList(&pl);
            break;
        }
        if (len<0) len = 0;         // 長さの指定が無い要求には本文が無い

        // Expect: 100-continue 等には対応しない．ブラウザが本文を送らずに待ち続けないように，すぐに断る
        if (strncasecmp_tList(pl, (char*)"Expect", 0, 1)!=NULL) {
            const char* mesg = "HTTP/1.1 417 Expectation Failed\r\nContent-Length: 0\r\nConnection: close\r\nProxy-Connection: close\r\n\r\n";
            del_tList(&pl);
            _send_all(bofd, (unsigned char*)mesg, (int)strlen(mesg), btm);
            break;
        }

        opts = _proxy_connection_options(pl);
        if (opts.buf==NULL) {
            del_tList(&pl);
            break;
        }
        // 終了の指定がある場合と，HTTP/1.0 以前の場合は，接続を維持しない
        last = _proxy_has_option((char*)opts.buf, "close", 5) || get_http_version_num(pl)<1.05;

        com = http_proxy_header_analyze(pl, &server, &sport, &btm, &keep);
        free_Buffer(&com);
        if (last) keep = FALSE;
        _proxy_del_hop_fields(pl, (char*)opts.buf);     // ブラウザとの接続の制御情報は，WWWサーバへ渡さない
        free_Buffer(&opts);
        if (btm<=0) btm = tmout;
        else        btm = Min(btm, 60);

        if (server.buf!=NULL && sport!=0) {
            ipa = get_ipaddr_byname((char*)server.buf, AF_INET);
            if (ipa!=NULL && myip!=NULL && !strcmp(ipa, myip)) {
                free_Buffer(&server);
                server = make_Buffer_bystr("127.0.0.1");
            }
            freeNull(ipa);

            if (server.buf!=NULL) www.sock = tcp_client_socket((char*)server.buf, sport);
        }
        free_Buffer(&server);

        if (www.sock<0) {
            del_tList(&pl);
            break;
        }

        // for HTTPS
        if (method==HTTP_CONNECT_METHOD) {
            const char* mesg = "HTTP/1.1 200 Connection established.\r\nProxy-Connection: close\r\n\r\n";
            del_tList(&pl);
            cc = _send_all(bofd, (unsigned char*)mesg, (int)strlen(mesg), btm);
            // 要求と一緒に届いていたデータを先に送る
            if (cc>0) cc = _send_all(www.sock, bws.buf.buf + bws.pos, _proxy_rest(&bws), wtm);
            if (cc>=0) cc = tcp_relay(bofd, www.sock, 5);
            break;
        }

        cc = _proxy_add_field(pl, "Connection", "close");       // WWWサーバとは要求ごとに接続し直す
        if (cc>=0) cc = _proxy_send_header(www.sock, pl, wtm);
        del_tList(&pl);
        if (cc>0) cc = _proxy_relay_body(&bws, www.sock, len, wtm, wtm);
        if (cc<0) break;

        www.buf.vldsz = www.pos = 0;
        cc = _proxy_relay_response(&www, bofd, btm, wtm, &keep, method);
        if (cc<0) break;

        socket_close(www.sock);     // 次のリクエストでは接続し直す．応答の後の余分なデータは捨てる
        www.sock = -1;

        if (keep) ready = _proxy_rest(&bws)>0 || recv_wait(bofd, btm);
    }

    socket_close(www.sock);
    free_Buffer(&bws.buf);
    free_Buffer(&www.buf);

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

WWW -> Browser の通信をリレーする．1xx の暫定応答を含めて，応答を 1つ中継する．

@param  bofd  ブラウザ側のソケット
@param  wofd  WWWサーバ側のソケット
@param  btm   ブラウザとのタイムアウト
@param  wtm   WWWサーバとのタイムアウト
@param  keep  @b TRUE  接続を（可能な限り）維持する
@n            @b FALSE 接続を維持しない．

@retval 0以上 中継したコンテンツのバイト数
@retval 0未満 エラー．コンテンツが Content-Length に足りない場合や，チャンク形式の終わりが無い場合を含む．
@retval JBXL_NET_RECV_TIMEOUT タイムアウト

@attention 要求のメソッドが分からないので，HEAD の応答には使用できない（来ない本文を待つ）．
@attention コンテンツの長さが分からない応答の場合は，keep が TRUE でも Proxy-Connection: close を付け，切断されるまで中継する．
*/
int  www2browser_relay(int bofd, int wofd, int btm, int wtm, int keep)
{
    int cc;
    proxy_conn www;

    memset(&www, 0, sizeof(www));
    www.sock = wofd;
    www.buf  = make_Buffer(RECVBUFSZ);
    if (www.buf.buf==NULL) return JBXL_MALLOC_ERROR;

    cc = _proxy_relay_response(&www, bofd, btm, wtm, &keep, HTTP_UNKNOWN_METHOD);
    free_Buffer(&www.buf);
    return cc;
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
                cx = _send_all(sofd, buf.buf, cc, tm);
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
                cx = _send_all(cofd, buf.buf, cc, tm);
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

@param  pl  プロトコルヘッダのリスト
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

@param  pl  プロトコルヘッダのリスト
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

/**
int  send_http_res_file(int sofd, char* fname, int mode)

ファイルの内容を，簡単なヘッダを付けて "200 OK" の HTTP の応答として送信する．

@param  sofd   接続相手へのソケット
@param  fname  送信するファイル名
@param  mode   HTTP_CONNECTION_CLOSE なら "Connection: Close"，それ以外は Keep-Alive を付ける（ファイルが空の場合は常に Close）．
               ソケットは閉じない

@retval 0以上  送信した本文のバイト数
@retval 負数   エラー．引数の誤り，ファイルの読み込み，送信の失敗
*/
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


/**
Basic 認証を要求する応答（401）を送信する．realm は "TTS" に固定．送信の失敗は分からない．

@param  sofd  送信するソケット．送信の失敗は通知しない
*/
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

