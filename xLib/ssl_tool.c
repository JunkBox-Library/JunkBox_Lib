/**
@brief   SSL暗号用ライブラリ
@file    ssl_tool.c
@author  Fumi.Iseki (C)

@par ライブラリ
--L/usr/local/ssl/lib -lssl -lcrypto 
--L/usr/lib64 -lssl -lcrypto -lcrypt

@par 転送データ（テキスト）形式
@code
通常転送データ：            [データ][\r][\n]
通常転送データ（複数行）：  [データ][\r][\n][データ][\r][\n]...[\r][\n][END][\r][\n]
暗号化時の転送データ：      [暗号化データ][\r][\n] （一行）
                                   |→復号→ [データ][\r][\n]....[\r][\n][END][\r][\n]
注）データを転送するとき，\r\n が生のデータの最後につくのか，暗号化されたデータの最後につくのか，よく注意しないといけない．
@endcode

@attention
このプログラムは OpenSSL を使用しています．@n
This product includes software developed by the OpenSSL Project
for use in the OpenSSL Toolkit. (http://www.openssl.org/)
*/

#include <limits.h>

#include "ssl_tool.h"
#include "dh_tool.h"


#ifdef ENABLE_SSL


//Buffer*  Base64_DHspki  = NULL;
//Buffer*  Base64_RSAspki = NULL;

//Buffer*  CRYPT_SharedKey        = NULL;
//const    EVP_CIPHER* CRYPT_Type = NULL;
//JBXL_DH* DHkey                  = NULL;

//int      KEYEX_Algorism = 0;
//int      CRYPT_Algorism = 0;


/*
typedef struct dh_st
{
    BIGNUM* p;
    BIGNUM* g;
    BIGNUM* pub_key;
    BIGNUM* priv_key; 
} DH;
 */


/*
###############################################################################################
for OpenSSL3
see https://stackoverflow.com/questions/71551116/openssl-3-diffie-hellman-key-exchange-c
see https://github.com/eugen15/diffie-hellman-cpp
###############################################################################################
*/


///////////////////////////////////////////////////////////////////////////////////////////////////////////
//

/**
int  gen_CRYPT_SharedKey(int keyex, Buffer spki, Buffer* shdkey, void* ptr)

鍵交換アルゴリズム keyex 下で，共有鍵を計算する．

自分のSPKIと秘密鍵は計算済みでなければならない．

@b keyex @n
@b SSL_SH: Diffie-Hellman の場合は，DHの秘密鍵が，DH_generate_key()（または gen_DHspki(), gnen_DHspki_fs(), 
get_DHspki_ff()でも良い）により計算（またはロード）され，void* ptr に格納されていなければならない．@n
ptr = (void*)dhkey @n
@b SSL_RSA: 未実装．FALSE を返す（以前は相手の SPKI をそのまま共有鍵にしていたが，SPKI は公開情報なので鍵にならない）．@n

@param  keyex   鍵交換アルゴリズム．現在サポートしているのは SSL_DH のみ．
@param  spki    相手の SPKI 
@param  shdkey  生成された共有鍵
@param  ptr     付加情報（SSL_DHの場合は JBXL_DH* ptr）

@retval TRUE   成功
@retval FALSE  失敗．共有鍵を計算できなかった場合（shdkey->buf==NULL）も FALSE

@see DH_generate_key()
*/
//Buffer   get_DHsharedkey   (Buffer pki,  JBXL_DH* dhkey);        // see dh_tools.c

int  gen_CRYPT_SharedKey(int keyex, Buffer spki, Buffer* shdkey, void* ptr)
{
    if (spki.buf==NULL || shdkey==NULL)  return FALSE;

    if (keyex==SSL_DH)  {
        JBXL_DH* dhkey = (JBXL_DH*)ptr;
        *shdkey = get_DHsharedkey(spki, dhkey);     // 共有鍵を得る
    }
    else return FALSE;                              // SSL_RSA は未実装

    if (shdkey->buf==NULL || shdkey->vldsz<=0) {
        free_Buffer(shdkey);
        return FALSE;
    }
    return TRUE;
}



///////////////////////////////////////////////////////////////////////////////////////////////////////////
//

int   udp_send_crypt_Buffer_sockaddr_in(int sock, Buffer* data,  struct sockaddr_in* sv, Buffer* key, EVP_CIPHER* cipher)
{
    int  cc = 0;
    Buffer buf;

    if (data==NULL) return JBXL_ARGS_ERROR;

    if (key!=NULL && cipher!=NULL) {
        buf = encode_EVPAPI_Buffer(*data, *key, cipher);
        if (buf.buf==NULL) return JBXL_SSL_ERROR;   // 暗号化に失敗した．平文は送らない
        cc = udp_send_Buffer_sockaddr_in(sock, &buf, sv);
        free_Buffer(&buf);
    }
    else {
        cc = udp_send_Buffer_sockaddr_in(sock, data, sv);
    }

    return cc;
}


int  udp_recv_crypt_Buffer_sockaddr_in(int sock, Buffer* data, struct sockaddr_in* sv, Buffer* key, EVP_CIPHER* cipher)
{  
    Buffer  buf;

    if (data==NULL) return JBXL_ARGS_ERROR;
    buf = make_Buffer(RECVBUFSZ);
    int cc = udp_recv_Buffer_sockaddr_in(sock, &buf, sv);
    if (cc<=0) {
        free_Buffer(&buf);
        return cc;
    }
   
    if (key!=NULL && cipher!=NULL) {
        Buffer dec = decode_EVPAPI_Buffer(buf, *key, cipher);
        if (dec.buf==NULL) cc = JBXL_SSL_ERROR;     // 復号に失敗した．受信データは返さない
        else cc = copy_Buffer(&dec, data);
        free_Buffer(&dec);
    }
    else {
        cc = copy_Buffer(&buf, data);
    }

    if (cc>=0) cc = data->vldsz;
    free_Buffer(&buf);
    return cc;
}



///////////////////////////////////////////////////////////////////////////////////////////////////////////
//

int   udp_send_crypt_Buffer(int sock, Buffer* data,  struct addrinfo* sv, Buffer* key, EVP_CIPHER* cipher)
{
    int  cc = 0;
    Buffer buf;

    if (data==NULL) return JBXL_ARGS_ERROR;

    if (key!=NULL && cipher!=NULL) {
        buf = encode_EVPAPI_Buffer(*data, *key, cipher);
        if (buf.buf==NULL) return JBXL_SSL_ERROR;   // 暗号化に失敗した．平文は送らない
        cc = udp_send_Buffer(sock, &buf, sv);
        free_Buffer(&buf);
    }
    else {
        cc = udp_send_Buffer(sock, data, sv);
    }

    return cc;
}


int  udp_recv_crypt_Buffer(int sock, Buffer* data, struct addrinfo* sv, Buffer* key, EVP_CIPHER* cipher)
{  
    Buffer  buf;

    if (data==NULL) return JBXL_ARGS_ERROR;
    buf = make_Buffer(RECVBUFSZ);
    int cc = udp_recv_Buffer(sock, &buf, sv);
    if (cc<=0) {
        free_Buffer(&buf);
        return cc;
    }
   
    if (key!=NULL && cipher!=NULL) {
        Buffer dec = decode_EVPAPI_Buffer(buf, *key, cipher);
        if (dec.buf==NULL) cc = JBXL_SSL_ERROR;     // 復号に失敗した．受信データは返さない
        else cc = copy_Buffer(&dec, data);
        free_Buffer(&dec);
    }
    else {
        cc = copy_Buffer(&buf, data);
    }

    if (cc>=0) cc = data->vldsz;
    free_Buffer(&buf);
    return cc;
}


/*
data の size バイトをすべて送る．send() が途中までしか送らなかった場合は残りを送り直す．

相手が接続を閉じていても SIGPIPE でプロセスが終了しないようにする（Linux などは MSG_NOSIGNAL，
macOS・BSD は SO_NOSIGPIPE）．SO_NOSIGPIPE を設定できなかった場合は，何も送らずに JBXL_NET_SEND_ERROR を返す．
どちらも無い環境（Windows には SIGPIPE が無い）以外でシグナルを抑止できない場合は，アプリ側で SIGPIPE を無視する必要がある．

@retval size  すべて送った
@retval JBXL_NET_SEND_ERROR  送信エラー（途中まで送った可能性がある．接続は使えない）
*/
#if defined(MSG_NOSIGNAL)
    #define  JBXL_SEND_FLAGS  MSG_NOSIGNAL
#else
    #define  JBXL_SEND_FLAGS  0
#endif

static int  _tcp_send_all(int sock, const unsigned char* data, int size)
{
    int sent = 0;
    if (data==NULL || size<0) return JBXL_ARGS_ERROR;
#if !defined(MSG_NOSIGNAL) && defined(SO_NOSIGPIPE)
    {
        int on = 1;     // 設定できなければ，SIGPIPE で終了する可能性があるので送らない
        if (setsockopt(sock, SOL_SOCKET, SO_NOSIGPIPE, (void*)&on, sizeof(on))!=0) return JBXL_NET_SEND_ERROR;
    }
#endif
    while (sent<size) {
        int cc = (int)send(sock, (const char*)data+sent, size-sent, JBXL_SEND_FLAGS);
        if (cc<0 && errno==EINTR) continue;
        if (cc<=0) return JBXL_NET_SEND_ERROR;
        sent += cc;
    }
    return size;
}


/*
size バイトを受信するまで待つ．

@retval size  受信した
@retval 0     最初のバイトを受信する前に相手が切断した
@retval JBXL_NET_RECV_ERROR  受信エラー，または途中で切断した
*/
static int  _tcp_recv_exact(int sock, unsigned char* data, int size)
{
    int got = 0;
    while (got<size) {
        int cc = (int)recv(sock, (char*)data+got, size-got, 0);
        if (cc<0 && errno==EINTR) continue;
        if (cc==0 && got==0) return 0;
        if (cc<=0) return JBXL_NET_RECV_ERROR;
        got += cc;
    }
    return size;
}


/**
int  tcp_send_crypt_Buffer(int sock, Buffer* data, Buffer* key, EVP_CIPHER* cipher)

data を暗号化して TCP で送る．暗号化する場合は，1件の暗号文を1つのフレームとして送る．

フレーム = 長さ(4Byte，ビッグエンディアン) || 暗号文（encode_EVPAPI_Buffer() の形式）@n
長さは 1 以上 SSL_CRYPT_FRAME_MAX 以下．TCP はデータの区切りを保持しないので，受信側は
tcp_recv_crypt_Buffer() で1フレームを揃えてから検証・復号する．
以前の版は暗号文をそのまま send() し，受信側は1回の recv() で受け取った分を1件の暗号文として扱っていたため，
暗号文が分割されたり連結されたりすると復号できなかった（通信形式が変わったので，両端で揃える必要がある）．

key または cipher が NULL の場合は，data をそのまま送る（フレームにしない．従来どおり）．@n
data->vldsz が負の場合は，従来の tcp_send_Buffer() と同じく data を文字列とみなし，vldsz に strlen() の値を設定する．
送信中に相手が接続を閉じても SIGPIPE は発生しない（_tcp_send_all() を参照）．

@param  sock    ソケット
@param  data    送るデータ
@param  key     共有鍵
@param  cipher  暗号方式

@retval 0以上   送信したバイト数（フレームの長さ情報を含む）．すべて送った場合だけ返す
@retval JBXL_ARGS_ERROR      data または data->buf が NULL
@retval JBXL_SSL_ERROR       暗号化に失敗した，または暗号文が長すぎる（何も送らない）
@retval JBXL_MALLOC_ERROR    メモリの確保に失敗した（何も送らない）
@retval JBXL_NET_SEND_ERROR  送信エラー（途中まで送った可能性がある．接続は終了すること）
*/
int  tcp_send_crypt_Buffer(int sock, Buffer* data, Buffer* key, EVP_CIPHER* cipher)
{
    int  cc;

    if (data==NULL || data->buf==NULL) return JBXL_ARGS_ERROR;
    if (data->vldsz<0) data->vldsz = (int)strlen((const char*)data->buf);    // 従来（tcp_send_Buffer()）どおり，文字列として扱う

    if (key==NULL || cipher==NULL) {
        return _tcp_send_all(sock, data->buf, data->vldsz);
    }

    Buffer enc = encode_EVPAPI_Buffer(*data, *key, cipher);
    if (enc.buf==NULL || enc.vldsz<=0 || enc.vldsz>SSL_CRYPT_FRAME_MAX) {   // 暗号化に失敗した．平文は送らない
        free_Buffer(&enc);
        return JBXL_SSL_ERROR;
    }

    Buffer frm = make_Buffer(enc.vldsz + 4);
    if (frm.buf==NULL) {
        free_Buffer(&enc);
        return JBXL_MALLOC_ERROR;
    }
    frm.buf[0] = (unsigned char)((enc.vldsz>>24) & 0xff);
    frm.buf[1] = (unsigned char)((enc.vldsz>>16) & 0xff);
    frm.buf[2] = (unsigned char)((enc.vldsz>>8)  & 0xff);
    frm.buf[3] = (unsigned char)( enc.vldsz      & 0xff);
    memcpy(frm.buf+4, enc.buf, enc.vldsz);
    frm.vldsz = enc.vldsz + 4;
    free_Buffer(&enc);

    cc = _tcp_send_all(sock, frm.buf, frm.vldsz);
    free_Buffer(&frm);
    return cc;
}


/**
int  tcp_recv_crypt_Buffer(int sock, Buffer* data, Buffer* key, EVP_CIPHER* cipher)

tcp_send_crypt_Buffer() で送られたデータを受信する．暗号化されている場合は，1フレームを揃えてから検証・復号する．

key または cipher が NULL の場合は，1回の受信で届いたデータをそのまま返す（従来どおり）．

@param  sock    ソケット
@param[out] data  受信したデータ（平文）．成功した場合だけ上書きする
@param  key     共有鍵
@param  cipher  暗号方式

@retval 1以上   data の長さ
@retval 0       相手が切断した（フレームの途中で切断した場合はエラー）
@retval JBXL_ARGS_ERROR      data が NULL
@retval JBXL_NET_RECV_ERROR  受信エラー，またはフレームの途中で切断した
@retval JBXL_SSL_ERROR       フレームの長さが不正，または検証・復号に失敗した
@retval JBXL_MALLOC_ERROR    メモリの確保に失敗した

@attention 暗号化している場合，負の戻り値はすべて「この接続は使えない」を意味する．再試行せずに接続を閉じること．
           フレームの長さを読んだ後で失敗すると（メモリ確保の失敗や長さの不正など），受信位置がフレームの途中に残り，
           同じ接続で次のフレームを正しく読めない．検証に失敗した場合も，改ざんや鍵の食い違いが考えられるので閉じる．
*/
int  tcp_recv_crypt_Buffer(int sock, Buffer* data, Buffer* key, EVP_CIPHER* cipher)
{
    int  cc;

    if (data==NULL) return JBXL_ARGS_ERROR;

    if (key==NULL || cipher==NULL) {
        Buffer buf = make_Buffer(RECVBUFSZ);
        if (buf.buf==NULL) return JBXL_MALLOC_ERROR;
        cc = tcp_recv_Buffer(sock, &buf);
        if (cc>0) {
            cc = copy_Buffer(&buf, data);
            if (cc>=0) cc = data->vldsz;
        }
        free_Buffer(&buf);
        return cc;
    }

    unsigned char hdr[4];
    cc = _tcp_recv_exact(sock, hdr, 4);
    if (cc<=0) return cc;
    unsigned long len = ((unsigned long)hdr[0]<<24) | ((unsigned long)hdr[1]<<16) | ((unsigned long)hdr[2]<<8) | (unsigned long)hdr[3];
    if (len==0 || len>SSL_CRYPT_FRAME_MAX) return JBXL_SSL_ERROR;

    Buffer enc = make_Buffer((int)len);
    if (enc.buf==NULL) return JBXL_MALLOC_ERROR;
    cc = _tcp_recv_exact(sock, enc.buf, (int)len);
    if (cc!=(int)len) {
        free_Buffer(&enc);
        return JBXL_NET_RECV_ERROR;
    }
    enc.vldsz = (int)len;

    Buffer dec = decode_EVPAPI_Buffer(enc, *key, cipher);
    free_Buffer(&enc);
    if (dec.buf==NULL) return JBXL_SSL_ERROR;     // 復号に失敗した．受信データは返さない
    cc = copy_Buffer(&dec, data);
    free_Buffer(&dec);
    if (cc>=0) cc = data->vldsz;
    return cc;
}


Buffer  get_plain_Buffer(Buffer data, Buffer* key, EVP_CIPHER* cipher)
{
    Buffer buf = init_Buffer();
    if (key==NULL || cipher==NULL) return buf;

    buf = decode_EVPAPI_Buffer(data, *key, cipher);
    return buf;
}


Buffer  get_crypt_Buffer(Buffer data, Buffer* key, EVP_CIPHER* cipher)
{
    Buffer buf = init_Buffer();
    if (key==NULL || cipher==NULL) return buf;

    buf = encode_EVPAPI_Buffer(data, *key, cipher);
    return buf;
}


/**
int  tcp_send_crypt_mesg(int sock, char* mesg, Buffer* key, EVP_CIPHER* cipher)

暗号化対応の転送関数．

暗号化データの最後には必ず @\r@\n がつく．生データの最後の @\r@\n はユーザの責任で付加する（通常はつける）．
key と cipher が NULL でない場合には暗号化し，Base64 にして @\r@\n をつけて送る．

tcp_send_crypt_mesgln(), tcp_send_crypt_sBufferln() は最後の改行コードの
取り扱いが混乱するので定義しない方が良い（と思う）．定義する場合は tcp_send_mesgln(),
tcp_send_sBufferln()とは使い方が異なることになるので注意が必要．

@param  sock    ソケット
@param  mesg    転送するデータ．
@param  key     暗号鍵へのポインタ．
@param  cipher  暗号方式

@retval 0以上   転送データ数．すべて送った場合だけ返す（send() が途中までしか送らなかった場合は残りを送り直す）
@retval JBXL_ARGS_ERROR      データが NULL
@retval JBXL_SSL_ERROR       暗号化に失敗した（何も送らない．平文で送ることはない）
@retval JBXL_MALLOC_ERROR    メモリの確保に失敗した（何も送らない）
@retval JBXL_NET_SEND_ERROR  送信エラー（途中まで送った可能性がある．接続は終了すること）

@code
tcp_send_crypt_mesg(sock, "OK\r\n");
@endcode
*/
int  tcp_send_crypt_mesg(int sock, char* mesg, Buffer* key, EVP_CIPHER* cipher)
{
    int  cc;
    Buffer enc, buf;

    if (mesg==NULL) return JBXL_ARGS_ERROR;

    if (key==NULL || cipher==NULL) {
        return _tcp_send_all(sock, (const unsigned char*)mesg, (int)strlen((const char*)mesg));
    }
    buf = make_Buffer_bystr(mesg);
    enc = encode_EVPAPI_Buffer(buf, *key, cipher);
    free_Buffer(&buf);
    if (enc.buf==NULL || enc.vldsz<=0) {        // 暗号化に失敗した．平文は送らない
        free_Buffer(&enc);
        return JBXL_SSL_ERROR;
    }
    buf = encode_base64_Buffer(enc);
    free_Buffer(&enc);
    if (buf.buf==NULL || cat_s2Buffer("\r\n", &buf)<0) {
        free_Buffer(&buf);
        return JBXL_MALLOC_ERROR;
    }
    cc = _tcp_send_all(sock, buf.buf, buf.vldsz);   // 1行（Base64 + CR LF）をすべて送る
    free_Buffer(&buf);
    return cc;
}


/**
int  tcp_send_crypt_sBuffer(int sock, Buffer* mesg, Buffer* key, EVP_CIPHER* cipher)

暗号化対応の転送関数．

暗号化データの最後には必ず @\r@\n がつく．生データの最後の @\r@\n はユーザの責任で付加する（通常はつける）．
key と cipher が NULL でない場合には暗号化し，Base64 にして @\r@\n をつけて送る．

tcp_send_crypt_mesgln(), tcp_send_crypt_sBufferln() は最後の改行コードの
取り扱いが混乱するので定義しない方が良い（と思う）．定義する場合は tcp_send_mesgln(),
tcp_send_sBufferln()とは使い方が異なることになるので注意が必要．

@param  sock    ソケット
@param  mesg    転送するデータ．
@param  key     暗号鍵へのポインタ．
@param  cipher  暗号方式

@retval 0以上   転送データ数．すべて送った場合だけ返す（send() が途中までしか送らなかった場合は残りを送り直す）
@retval JBXL_ARGS_ERROR      データが NULL
@retval JBXL_SSL_ERROR       暗号化に失敗した（何も送らない．平文で送ることはない）
@retval JBXL_MALLOC_ERROR    メモリの確保に失敗した（何も送らない）
@retval JBXL_NET_SEND_ERROR  送信エラー（途中まで送った可能性がある．接続は終了すること）

@code
tcp_send_crypt_mesg(sock, "OK\r\n");
@endcode
*/
int  tcp_send_crypt_sBuffer(int sock, Buffer* mesg, Buffer* key, EVP_CIPHER* cipher)
{
    int  cc;
    Buffer enc, buf;

    if (mesg==NULL || mesg->buf==NULL) return JBXL_ARGS_ERROR;

    if (key==NULL || cipher==NULL) {
        return _tcp_send_all(sock, (const unsigned char*)mesg->buf, (int)strlen((const char*)mesg->buf));
    }
    enc = encode_EVPAPI_Buffer(*mesg, *key, cipher);
    if (enc.buf==NULL || enc.vldsz<=0) {        // 暗号化に失敗した．平文は送らない
        free_Buffer(&enc);
        return JBXL_SSL_ERROR;
    }
    buf = encode_base64_Buffer(enc);
    free_Buffer(&enc);
    if (buf.buf==NULL || cat_s2Buffer("\r\n", &buf)<0) {
        free_Buffer(&buf);
        return JBXL_MALLOC_ERROR;
    }
    cc = _tcp_send_all(sock, buf.buf, buf.vldsz);   // 1行（Base64 + CR LF）をすべて送る
    free_Buffer(&buf);
    return cc;
}


/**
Buffer  get_plain_message(char* mesg, Buffer* key, EVP_CIPHER* cipher)

復号化関数．復号の前に Base64のデコードを行なう．

key または cipher が NULL の場合は変換を行なわない（複製を返す）．

@param  mesg    変換するメッセージ
@param  key     暗号鍵へのポインタ．
@param  cipher  暗号方式

@return 変換されたメッセージ．要 free_Buffer()．復号に失敗した場合（Base64 として復号できない場合を含む）は buf==NULL．
        以前は失敗すると元のメッセージ（平文）をそのまま返していたので，平文の受け入れや送出につながっていた．
*/
Buffer  get_plain_message(char* mesg, Buffer* key, EVP_CIPHER* cipher)
{
    Buffer  buf, dec;

    buf = make_Buffer_bystr(mesg);
    //DEBUG_MODE PRINT_ESC(" MESG -> [%s]\n", mesg);
    if (key==NULL || cipher==NULL) return buf;

    dec = decode_base64_Buffer(buf);
    free_Buffer(&buf);
    if (dec.vldsz>0) buf = decode_EVPAPI_Buffer(dec, *key, cipher);  // 失敗すると buf==NULL
    else buf = init_Buffer();               // Base64 として復号できない．以前は平文として返していた
    free_Buffer(&dec);
    return buf;
}


/**
Buffer  get_plain_sBuffer(Buffer mesg, Buffer* key, EVP_CIPHER* cipher)

復号化関数．復号の前に Base64のデコードを行なう．

key または cipher が NULL の場合は変換を行なわない（複製を返す）．

@param  mesg    変換するメッセージ
@param  key     暗号鍵へのポインタ．
@param  cipher  暗号方式

@return 変換されたメッセージ．要 free_Buffer()．復号に失敗した場合（Base64 として復号できない場合を含む）は buf==NULL．
        以前は失敗すると元のメッセージ（平文）をそのまま返していたので，平文の受け入れや送出につながっていた．
*/
Buffer  get_plain_sBuffer(Buffer mesg, Buffer* key, EVP_CIPHER* cipher)
{
    Buffer buf, dec;

    buf = dup_Buffer(mesg);
    //DEBUG_MODE PRINT_ESC(" MESG -> [%s]\n", (char*)mesg.buf);
    if (key==NULL || cipher==NULL) return buf;

    dec = decode_base64_Buffer(buf);
    free_Buffer(&buf);
    if (dec.vldsz>0) buf = decode_EVPAPI_Buffer(dec, *key, cipher);  // 失敗すると buf==NULL
    else buf = init_Buffer();               // Base64 として復号できない．以前は平文として返していた
    free_Buffer(&dec);
    return buf;
}


/**
Buffer  get_crypt_message(char* mesg, Buffer* key, EVP_CIPHER* cipher)

暗号化関数．暗号化に加えて Base64符号化も行なう．

key または cipher が NULL の場合は変換を行なわない（複製を返す）．

@param  mesg    変換するメッセージ
@param  key     暗号鍵へのポインタ．
@param  cipher  暗号方式

@return 変換されたメッセージ．要 free_Buffer()．暗号化に失敗した場合は buf==NULL．
        以前は失敗すると元のメッセージ（平文）をそのまま返していたので，平文の受け入れや送出につながっていた．
*/
Buffer  get_crypt_message(char* mesg, Buffer* key, EVP_CIPHER* cipher)
{
    Buffer  buf, enc;

    buf = make_Buffer_bystr(mesg);
    if (key==NULL || cipher==NULL) return buf;

    enc = encode_EVPAPI_Buffer(buf, *key, cipher);
    free_Buffer(&buf);
    if (enc.vldsz>0) buf = encode_base64_Buffer(enc);   // 失敗すると buf==NULL
    else buf = init_Buffer();               // 暗号化に失敗した．以前は平文を返していた
    free_Buffer(&enc);
    return buf;
}


/**
Buffer  get_crypt_sBuffer(Buffer mesg, Buffer* key, EVP_CIPHER* cipher)

暗号化関数．暗号化に加えて Base64符号化も行なう．

key または cipher が NULL の場合は変換を行なわない（複製を返す）．

@param  mesg    変換するメッセージ
@param  key     暗号鍵へのポインタ．
@param  cipher  暗号方式

@return 変換されたメッセージ．要 free_Buffer()．暗号化に失敗した場合は buf==NULL．
        以前は失敗すると元のメッセージ（平文）をそのまま返していたので，平文の受け入れや送出につながっていた．
*/
Buffer  get_crypt_sBuffer(Buffer mesg, Buffer* key, EVP_CIPHER* cipher)
{
    Buffer  buf, enc;

    buf = dup_Buffer(mesg);
    if (key==NULL || cipher==NULL) return buf;

    enc = encode_EVPAPI_Buffer(buf, *key, cipher);
    free_Buffer(&buf);
    if (enc.vldsz>0) buf = encode_base64_Buffer(enc);   // 失敗すると buf==NULL
    else buf = init_Buffer();               // 暗号化に失敗した．以前は平文を返していた
    free_Buffer(&enc);
    return buf;
}



///////////////////////////////////////////////////////////////////////////////////////////////////////////
// Client's Side Check 
//

/**
int  check_server_spki(char* filename, Buffer ipaddr, Buffer spki)

サーバから得た SPKIを，以前保存しておいた SPKIと比較して，サーバの正当性を検査する．

ファイル中にSPKIが無い場合は，新規のサーバとして，IPアドレスとSPKIを保存する．
クライアント側でサーバの認識に使用する．

@param  filename  鍵が保存されているファイル
@param  ipaddr    サーバのIPアドレス（文字列型）例：192.168.1.1
@param  spki      サーバのSPKI(DER)．

@retval TRUE      サーバのSPKIは以前保存したSPKIに一致した．または新規のサーバ．
                  新規のサーバで，ファイルに保存できなかった場合も TRUE を返す（次回も新規のサーバとして扱われる）．
@retval FALSE     サーバのSPKIは以前保存したSPKIに一致しない．または filename が NULL．
 */
int  check_server_spki(Buffer ipaddr, Buffer spki, char* filename)
{
    Buffer  buf;
    FILE*    fp;

    buf = init_Buffer();
    if (filename==NULL) return FALSE;

    fp = fopen(filename, "rb");
    if (fp!=NULL) {
        buf = read_spki_with_ipaddr(ipaddr, fp);
        fclose(fp);
        if (buf.buf!=NULL) {
            if (bincmp_Buffer(buf, spki)) {
                free_Buffer(&buf);
                return FALSE;
            }
        }
    }

    if (buf.buf==NULL) {
        fp = file_chmod_open(filename, (char*)"a", S_IRUSR | S_IWUSR);
        if (fp!=NULL) {
            save_spki_with_ipaddr(ipaddr, spki, fp);
            fclose(fp);
        }
    }
    else free_Buffer(&buf);

    return TRUE;
}


/**
int  save_spki_with_ipaddr(Buffer ipa, Buffer pki, FILE* fp)

サーバの公開鍵情報（X.509の SubjectPublicKeyInfo）を識別子ipa と共にファイルに保存する．

識別子には通常は IPアドレスが使用される．@n
識別子，鍵情報の順で保存される．既にファイルが存在する場合はデータはファイルの最後に追加される．@n
識別子にIPアドレスを使用することにより，クライアント側でのサーバ認証に使用する．

@param  ipa   識別子．通常はサーバのIPアドレス．
@param  pki   保存する鍵情報（DER）．
@param  fp    保存先のファイル記述子

@retval TRUE  成功．
@retval FALSE 失敗．
*/
int  save_spki_with_ipaddr(Buffer ipa, Buffer pki, FILE* fp)
{    
    unsigned int  md;

    if (fp==NULL) return FALSE;

    md = JBXL_FIO_IPADDRESS | JBXL_FIO_STRING;
    if (!save_tagged_Buffer(ipa, fp, md, FALSE)) return FALSE;

    md = JBXL_FIO_SPKI | JBXL_FIO_ORIGINAL;
    if (!save_tagged_Buffer(pki, fp, md, FALSE)) return FALSE;

    return  TRUE;
}


/**
Buffer  read_spki_with_ipaddr(Buffer ipa, FILE* fp)

IPアドレス ipaを持つサーバの公開鍵情報（X.509の SubjectPublicKeyInfo）をファイルから読み込む．

@param  ipa  検索するIPアドレス
@param  fp   読み込むファイル記述子

@return IPアドレスipa の鍵情報(DER)．見つからない場合は buf==NULL
*/
Buffer  read_spki_with_ipaddr(Buffer ipa, FILE* fp)
{
    unsigned int  md;
    Buffer  ips, pki;

    pki = init_Buffer();
    if (ipa.buf==NULL || fp==NULL) return pki;

    md  = JBXL_FIO_IPADDRESS | JBXL_FIO_STRING;

    ips = read_tagged_Buffer(fp, &md);
    while (!feof(fp) && (ips.buf==NULL || strcmp_Buffer(ipa, ips))) {
        free_Buffer(&ips);
        md  = JBXL_FIO_IPADDRESS | JBXL_FIO_STRING;
        ips = read_tagged_Buffer(fp, &md);
    }
        
    if (ips.buf!=NULL && !strcmp_Buffer(ipa, ips)) {
        md  = JBXL_FIO_SPKI | JBXL_FIO_ORIGINAL;    
        pki = read_tagged_Buffer(fp, &md);
    }
    free_Buffer(&ips);

    return pki;
}



///////////////////////////////////////////////////////////////////////////////////////////////////////////
// EVP API
//

/**
EVP_CIPHER* init_EVPAPI_Buffer(int type)

共通鍵暗号のアルゴリズムを指定する．

@param  type   暗号化オブジェクト（暗号化手法）
 現在サポートしているのは SSL_AES128CBC, SSL_3DES3CBC のみ

@return  暗号化方式．要 free()

OpenSSLの暗号化オブジェクトの種類（一部）．
@code
- AES:      EVP_aes_#_X()  #は 128, 192, 256  Xは ecb, cbc, cfb, ofb  例：EVP_aes_128_cbc()
- Blowfish: EVP_bf_X()  Xは ecb, cbc, cfb, ofb
- DES:      EVP_des_X() Xは ecb, cbc, cfb, ofb
- 3DES:     EVP_des_ede(),  EVP_des_ede_X()    Xは cbc, cfb, ofb
            EVP_des_ede3(), EVP_des_ede3_X()   Xは cbc, cfb, ofb
- RC4:      EVP_rc4(), EVP_rc4_40()
@endcode
*/
EVP_CIPHER* init_EVPAPI_Buffer(int type)
{
    EVP_CIPHER* cipher = NULL;

    if (type==SSL_AES128CBC) {
        cipher = (EVP_CIPHER*)EVP_aes_128_cbc();
    }
    else if (type==SSL_3DES3CBC) {
        cipher = (EVP_CIPHER*)EVP_des_ede3_cbc();
    }

    return cipher;
}


/*
共通鍵暗号のデータ形式（2026年12月以降）

    暗号文 = VER(1Byte, SSL_EVP_FORMAT_VERSION) || IV(iv_size Byte, 乱数) || CBC暗号文 || MAC(32Byte)
    MAC    = HMAC-SHA256(MAC鍵, VER || IV || CBC暗号文)

暗号鍵と MAC鍵は，共有鍵 shdkey から HMAC-SHA256(shdkey, ラベル) で別々に導出する．
復号では，MAC を定数時間で比較し，一致した場合だけ復号する（改ざんされたデータは復号しない）．

以前の形式（IV を共有鍵の末尾から作る固定値で，MAC 無し）は，SSL_LEGACY_EVP_FORMAT
（または ISNET_LEGACY_KEY）を定義してコンパイルした場合だけ使う．2つの形式に互換性は無い．
*/
#define  SSL_EVP_FORMAT_VERSION  0x01
#define  SSL_EVP_MAC_SIZE        32          // HMAC-SHA256
#define  SSL_EVP_KEY_SIZE        32          // 導出する鍵の長さ（SHA256 の出力長）


#ifdef SSL_LEGACY_EVP_FORMAT

// 以前の形式（互換用）
static Buffer  _decode_EVPAPI_Buffer_legacy(Buffer buf, Buffer shdkey, EVP_CIPHER* cipher)
{
    Buffer result = init_Buffer();
    if (buf.buf==NULL || buf.vldsz<0 || shdkey.buf==NULL || cipher==NULL) return result;

    int key_size = EVP_CIPHER_key_length(cipher);
    int block_size = EVP_CIPHER_block_size(cipher);
    int iv_size = EVP_CIPHER_iv_length(cipher);
    if (key_size<=0 || iv_size<0 || iv_size>SSL_IV_SIZE || shdkey.vldsz<SSL_IV_SIZE ||
        shdkey.vldsz<key_size || block_size<=0 || buf.vldsz>INT_MAX-block_size) return result;

    EVP_CIPHER_CTX* ctx = EVP_CIPHER_CTX_new();
    if (ctx==NULL) return result;

    const unsigned char* iv = shdkey.buf+shdkey.vldsz-SSL_IV_SIZE;
    if (EVP_DecryptInit_ex(ctx, cipher, NULL, shdkey.buf, iv)==1) {
        result = make_Buffer(buf.vldsz+block_size);
        int count, tail;
        if (result.buf!=NULL) {
            if (EVP_DecryptUpdate(ctx, result.buf, &count, buf.buf, buf.vldsz)==1 &&
                EVP_DecryptFinal_ex(ctx, result.buf+count, &tail)==1) {
                result.vldsz = count+tail;
                result.buf[result.vldsz] = '\0';
            }
            else free_Buffer(&result);
        }
    }
    EVP_CIPHER_CTX_free(ctx);
    return result;
}


static Buffer  _encode_EVPAPI_Buffer_legacy(Buffer buf, Buffer shdkey, EVP_CIPHER* cipher)
{
    Buffer result = init_Buffer();
    if (buf.buf==NULL || buf.vldsz<0 || shdkey.buf==NULL || cipher==NULL) return result;

    int key_size = EVP_CIPHER_key_length(cipher);
    int block_size = EVP_CIPHER_block_size(cipher);
    int iv_size = EVP_CIPHER_iv_length(cipher);
    if (key_size<=0 || iv_size<0 || iv_size>SSL_IV_SIZE || shdkey.vldsz<SSL_IV_SIZE ||
        shdkey.vldsz<key_size || block_size<=0 || buf.vldsz>INT_MAX-block_size) return result;

    EVP_CIPHER_CTX* ctx = EVP_CIPHER_CTX_new();
    if (ctx==NULL) return result;

    const unsigned char* iv = shdkey.buf+shdkey.vldsz-SSL_IV_SIZE;
    if (EVP_EncryptInit_ex(ctx, cipher, NULL, shdkey.buf, iv)==1) {
        result = make_Buffer(buf.vldsz+block_size);
        int count, tail;
        if (result.buf!=NULL) {
            if (EVP_EncryptUpdate(ctx, result.buf, &count, buf.buf, buf.vldsz)==1 &&
                EVP_EncryptFinal_ex(ctx, result.buf+count, &tail)==1) {
                result.vldsz = count+tail;
                result.buf[result.vldsz] = '\0';
            }
            else free_Buffer(&result);
        }
    }
    EVP_CIPHER_CTX_free(ctx);
    return result;
}

#else

/*
共有鍵から暗号鍵と MAC鍵を導出する．
*/
static int  _evp_derive_keys(Buffer shdkey, unsigned char* enckey, unsigned char* mackey)
{
    static const char enclabel[] = "JunkBox_Lib EVP encryption key";
    static const char maclabel[] = "JunkBox_Lib EVP MAC key";
    unsigned int len = 0;

    if (HMAC(EVP_sha256(), shdkey.buf, shdkey.vldsz, (const unsigned char*)enclabel, strlen(enclabel), enckey, &len)==NULL ||
        len!=SSL_EVP_KEY_SIZE) return FALSE;
    len = 0;
    if (HMAC(EVP_sha256(), shdkey.buf, shdkey.vldsz, (const unsigned char*)maclabel, strlen(maclabel), mackey, &len)==NULL ||
        len!=SSL_EVP_KEY_SIZE) return FALSE;
    return TRUE;
}

#endif


/**
Buffer  decode_EVPAPI_Buffer(Buffer buf, Buffer shdkey, EVP_CIPHER* cipher)

init_EVPAPI_Buffer() によって指定された方法により 暗号文bufを復号する．
暗号文の形式は encode_EVPAPI_Buffer() を参照．MAC が一致しない（改ざんされた，鍵が違う，形式が違う）場合は復号しない．

@param  buf     復号する暗号データ
@param  shdkey  共有キー（SSL_IV_SIZE Byte 以上）
@param  cipher  暗号方式

@return 復号文（平文）．要 free_Buffer()．失敗した場合は buf==NULL
*/
Buffer  decode_EVPAPI_Buffer(Buffer buf, Buffer shdkey, EVP_CIPHER* cipher)
{
#ifdef SSL_LEGACY_EVP_FORMAT
    return _decode_EVPAPI_Buffer_legacy(buf, shdkey, cipher);
#else
    Buffer result = init_Buffer();
    if (buf.buf==NULL || buf.vldsz<0 || shdkey.buf==NULL || shdkey.vldsz<SSL_IV_SIZE || cipher==NULL) return result;

    int key_size   = EVP_CIPHER_key_length(cipher);
    int block_size = EVP_CIPHER_block_size(cipher);
    int iv_size    = EVP_CIPHER_iv_length(cipher);
    if (key_size<=0 || key_size>SSL_EVP_KEY_SIZE || iv_size<=0 || iv_size>SSL_IV_SIZE || block_size<=0) return result;
    if (buf.vldsz < 1 + iv_size + block_size + SSL_EVP_MAC_SIZE) return result;
    if (buf.buf[0]!=SSL_EVP_FORMAT_VERSION) return result;

    unsigned char enckey[SSL_EVP_KEY_SIZE], mackey[SSL_EVP_KEY_SIZE];
    unsigned char mac[EVP_MAX_MD_SIZE];
    unsigned int  maclen = 0;
    int len = buf.vldsz - SSL_EVP_MAC_SIZE;         // MAC の対象（VER || IV || 暗号文）の長さ

    if (_evp_derive_keys(shdkey, enckey, mackey) &&
        HMAC(EVP_sha256(), mackey, SSL_EVP_KEY_SIZE, buf.buf, len, mac, &maclen)!=NULL &&
        maclen==SSL_EVP_MAC_SIZE && CRYPTO_memcmp(mac, buf.buf+len, SSL_EVP_MAC_SIZE)==0) {

        EVP_CIPHER_CTX* ctx = EVP_CIPHER_CTX_new();
        if (ctx!=NULL) {
            const unsigned char* iv = buf.buf + 1;
            int ctlen = len - 1 - iv_size;
            result = make_Buffer(ctlen + block_size);
            if (result.buf!=NULL) {
                int count = 0, tail = 0;
                if (EVP_DecryptInit_ex(ctx, cipher, NULL, enckey, iv)==1 &&
                    EVP_DecryptUpdate(ctx, result.buf, &count, iv+iv_size, ctlen)==1 &&
                    EVP_DecryptFinal_ex(ctx, result.buf+count, &tail)==1) {
                    result.vldsz = count + tail;
                    result.buf[result.vldsz] = '\0';
                }
                else free_Buffer(&result);
            }
            EVP_CIPHER_CTX_free(ctx);
        }
    }
    OPENSSL_cleanse(enckey, sizeof(enckey));
    OPENSSL_cleanse(mackey, sizeof(mackey));
    return result;
#endif
}


/**
Buffer  encode_EVPAPI_Buffer(Buffer buf, Buffer shdkey, EVP_CIPHER* cipher)

init_EVPAPI_Buffer() によって指定された方法により buf を暗号化する．

暗号文は VER(1Byte) || IV(乱数) || CBC暗号文 || HMAC-SHA256(32Byte) の形式．
暗号鍵と MAC鍵は共有鍵 shdkey から導出する．IV は暗号化のたびに乱数で生成するので，同じ平文でも暗号文は毎回異なる．
SSL_LEGACY_EVP_FORMAT（または ISNET_LEGACY_KEY）を定義した場合は以前の形式（固定 IV，MAC 無し）になる．

@param  buf     暗号化するデータ
@param  shdkey  共有キー（SSL_IV_SIZE Byte 以上）
@param  cipher  暗号方式

@return 暗号文．要 free_Buffer()．失敗した場合は buf==NULL
*/
Buffer  encode_EVPAPI_Buffer(Buffer buf, Buffer shdkey, EVP_CIPHER* cipher)
{
#ifdef SSL_LEGACY_EVP_FORMAT
    return _encode_EVPAPI_Buffer_legacy(buf, shdkey, cipher);
#else
    Buffer result = init_Buffer();
    if (buf.buf==NULL || buf.vldsz<0 || shdkey.buf==NULL || shdkey.vldsz<SSL_IV_SIZE || cipher==NULL) return result;

    int key_size   = EVP_CIPHER_key_length(cipher);
    int block_size = EVP_CIPHER_block_size(cipher);
    int iv_size    = EVP_CIPHER_iv_length(cipher);
    if (key_size<=0 || key_size>SSL_EVP_KEY_SIZE || iv_size<=0 || iv_size>SSL_IV_SIZE || block_size<=0) return result;
    if (buf.vldsz > INT_MAX - 1 - iv_size - block_size - SSL_EVP_MAC_SIZE) return result;

    unsigned char enckey[SSL_EVP_KEY_SIZE], mackey[SSL_EVP_KEY_SIZE];
    if (_evp_derive_keys(shdkey, enckey, mackey)) {
        EVP_CIPHER_CTX* ctx = EVP_CIPHER_CTX_new();
        if (ctx!=NULL) {
            result = make_Buffer(1 + iv_size + buf.vldsz + block_size + SSL_EVP_MAC_SIZE);
            if (result.buf!=NULL) {
                unsigned char* iv = result.buf + 1;
                int count = 0, tail = 0, ok = FALSE;
                result.buf[0] = SSL_EVP_FORMAT_VERSION;
                if (RAND_bytes(iv, iv_size)==1 &&
                    EVP_EncryptInit_ex(ctx, cipher, NULL, enckey, iv)==1 &&
                    EVP_EncryptUpdate(ctx, iv+iv_size, &count, buf.buf, buf.vldsz)==1 &&
                    EVP_EncryptFinal_ex(ctx, iv+iv_size+count, &tail)==1) {
                    int len = 1 + iv_size + count + tail;
                    unsigned int maclen = 0;
                    if (HMAC(EVP_sha256(), mackey, SSL_EVP_KEY_SIZE, result.buf, len, result.buf+len, &maclen)!=NULL &&
                        maclen==SSL_EVP_MAC_SIZE) {
                        result.vldsz = len + SSL_EVP_MAC_SIZE;
                        result.buf[result.vldsz] = '\0';
                        ok = TRUE;
                    }
                }
                if (!ok) free_Buffer(&result);
            }
            EVP_CIPHER_CTX_free(ctx);
        }
    }
    OPENSSL_cleanse(enckey, sizeof(enckey));
    OPENSSL_cleanse(mackey, sizeof(mackey));
    return result;
#endif
}


/**
void   free_EVP_CIPHER(EVP_CIPHER** p_cipher)
*/
void   free_EVP_CIPHER(EVP_CIPHER** p_cipher)
{
    if (p_cipher==NULL || *p_cipher==NULL) return;

    //free(*p_cipher);    // EVP_CIPHER* は解放する必要がない？
    *p_cipher = NULL;

    return;
}



///////////////////////////////////////////////////////////////////////////////////////////////////////////
// SSL/TLS
//         Reference: http://h71000.www7.hp.com/doc/83final/BA554_90007/ch04s03.html
//                    http://x68000.q-e-d.net/~68user/net/
//

/**
<b>SSL/TLS 関数</b>

@attention
注：この関数群では，SSL_CTX* と SSL* の変数は一対一に対応している
効率は悪いが，ソースが見易くなる．
CTX: 証明書の取り扱い
*/


/**
void  ssl_init()

SSL/TLS の初期化を行う．これに先立って，乱数の初期化も行っておいた方が良い．
*/
void  ssl_init()
{
    SSL_library_init();
    SSL_load_error_strings();
}



/**
SSL_CTX*  ssl_client_setup(char* ca)

SSL/TLS のクライントソケット作成の前処理．@n
認証局証明書等を設定し，SSLコンテキストを返す．@n
SSL/TLSのクライントソケットを作成する前に，必ず実行しなければならない．

@param  ca       認証局の自己証明書 PEM形式．クライアント認証用．NULL可．

@retval NULL以外 SSLコンテキストへのポインタ．
@retval NULL     エラー．
*/
SSL_CTX*  ssl_client_setup(char* ca)
{
    SSL_CTX* ssl_ctx;

#if OPENSSL_VERSION_NUMBER < 0x10101000L
    ssl_ctx = SSL_CTX_new(SSLv23_client_method());
#else
    ssl_ctx = SSL_CTX_new(TLS_client_method());
#endif
    if (ssl_ctx==NULL) return NULL;

    // 認証局データを読み込む（PEMデータ）
    if (ca!=NULL && SSL_CTX_load_verify_locations(ssl_ctx, ca, NULL)!=1) {
        SSL_CTX_free(ssl_ctx);
        return NULL;
    }
    if (ca==NULL) SSL_CTX_set_default_verify_paths(ssl_ctx);

    return ssl_ctx;
}


/**
SSL*  ssl_client_socket(int sock, SSL_CTX* ssl_ctx, int mode)

SSL/TLS のストリームを作成し，ソケットと関連付ける．@n
これにより相手（SSLをしゃべるサーバ）とSSL/TLS通信が可能になる．

@param  sock     SSL通信を行うソケット．
@param  ssl_ctx  SSLコンテキストへのポインタ．
@param  mode     サーバ証明書のチェックを行うか？
@param  mode     @b ON:  SSL_CTX に設定した接続先ホスト名と証明書を照合する．ホスト名が設定されていなければ NULL を返す．
                         OpenSSL 1.1 系では設定済みのホスト名を確かめられないので，常に NULL を返す．
                         接続先を明示する ssl_client_socket_named() を使うこと（1.1.0 以降で使える）．
@param  mode     @b OFF: この関数では検証を追加しない．

@retval NULL以外 SSL用ストリームへのポインタ．
@retval NULL     エラー．

@attention この関数によって取得した SSL* 変数は，必ず ssl_close() でクローズすること．
*/
static SSL* connect_ssl_client(int sock, SSL_CTX* ctx, int verify, const char* hostname)
{
    if (ctx==NULL) return NULL;
    SSL* ssl = SSL_new(ctx);
    if (ssl==NULL) return NULL;

    if (verify) {
#if OPENSSL_VERSION_NUMBER >= 0x10100000L
        X509_VERIFY_PARAM* params = SSL_get0_param(ssl);
        unsigned char ip[16];
        if (hostname!=NULL) {
            int numeric = inet_pton(AF_INET, hostname, ip)==1 || inet_pton(AF_INET6, hostname, ip)==1;
            int configured = numeric ? X509_VERIFY_PARAM_set1_ip_asc(params, hostname)
                                     : SSL_set1_host(ssl, hostname);
            if (configured!=1 || (!numeric && SSL_set_tlsext_host_name(ssl, hostname)!=1)) goto fail;
        }
        else {
#if OPENSSL_VERSION_NUMBER >= 0x30000000L
            // SSL_CTX 側で設定した接続先ホスト名があるか（X509_VERIFY_PARAM_get0_host() は OpenSSL 3.0 から）
            if (X509_VERIFY_PARAM_get0_host(params, 0)==NULL) goto fail;
#else
            goto fail;      // 1.1 系では設定済みのホスト名を確かめられない．ssl_client_socket_named() を使うこと
#endif
        }
#else
        goto fail;
#endif
        SSL_set_verify(ssl, SSL_VERIFY_PEER, NULL);
    }

    if (SSL_set_fd(ssl, sock)!=1 || SSL_connect(ssl)!=1) goto fail;
    if (verify && SSL_get_verify_result(ssl)!=X509_V_OK) goto fail;
    return ssl;

fail:
    SSL_free(ssl);
    return NULL;
}


SSL* ssl_client_socket(int sock, SSL_CTX* ssl_ctx, int mode)
{
    return connect_ssl_client(sock, ssl_ctx, mode==ON, NULL);
}


/**
SSL*  ssl_client_socket_named(int sock, SSL_CTX* ssl_ctx, const char* hostname)

接続先 hostname（ホスト名または IP アドレス）を指定して SSL/TLS で接続し，サーバ証明書を検証する．
ホスト名の場合は SNI も設定する．OpenSSL 1.1.0 以降で使える（それより前は NULL を返す）．

@param  sock      SSL通信を行うソケット．
@param  ssl_ctx   SSLコンテキストへのポインタ．
@param  hostname  接続先．NULL や空文字列は不可．

@retval NULL以外 SSL用ストリームへのポインタ．ssl_close() でクローズすること．
@retval NULL     エラー（証明書の検証に失敗した場合を含む）．
*/
SSL* ssl_client_socket_named(int sock, SSL_CTX* ssl_ctx, const char* hostname)
{
    if (hostname==NULL || *hostname=='\0') return NULL;
    return connect_ssl_client(sock, ssl_ctx, TRUE, hostname);
}

/**
SSL_CTX*  ssl_server_setup(char* crt_fn, char* key_fn, char* chn_fn)

SSL/TLS のサーバソケット作成の前処理．@n
サーバ証明書等を設定し，SSLコンテキストを返す．@n
SSL/TLS のサーバソケットを作成する前に，必ず実行しなければならない．@n
中間証明書が必要な場合，crt_fn にフルチェーンのファイルを指定しても良い．
その場合は，chn_fn に NULL を指定する． 

@param  crt_fn  サーバ証明書のファイル名（PEM形式）
@param  key_fn  サーバの秘密鍵のファイル名（PEM形式）
@param  chn_fn  証明書チェーンのファイル名（PEM形式）

@return SSLコンテキストへのポインタ．エラーの場合は NULLが返る．
*/
SSL_CTX*  ssl_server_setup(char* crt_fn, char* key_fn, char* chn_fn)
{
    int  ret;
    SSL_CTX* ssl_ctx;

    //
#if OPENSSL_VERSION_NUMBER < 0x10101000L
    ssl_ctx = SSL_CTX_new(SSLv23_server_method());
#else
    ssl_ctx = SSL_CTX_new(TLS_server_method());
#endif
    if (ssl_ctx==NULL) return NULL;

    // サーバ証明書と秘密鍵の読み込み
    if (crt_fn!=NULL && key_fn!=NULL) {
        if (chn_fn!=NULL) {
            ret = SSL_CTX_use_certificate_file(ssl_ctx, crt_fn, SSL_FILETYPE_PEM);
        }
        else {
            ret = ssl_read_fullchain_cert_file(ssl_ctx, crt_fn);
        }

        if (ret==1) {
            ret = SSL_CTX_use_PrivateKey_file(ssl_ctx, key_fn, SSL_FILETYPE_PEM);
        }
        
        if (ret==1 && chn_fn!=NULL) {
            ret = ssl_add_chain_file(ssl_ctx, chn_fn);
        }

        if (ret!=1) {
            SSL_CTX_free(ssl_ctx);
            return NULL;
        }

        //SSL_CTX_set_verify(ssl_ctx, SSL_VERIFY_PEER, NULL);   // Client Certificate
        //SSL_CTX_set_verify_depth(ssl_ctx, 1);
    }

    return ssl_ctx;
}


/**
int  ssl_add_chain_file(SSL_CTX* ssl_ctx, char* file)

証明書チェーンのファイルからすべての中間証明書を読み込んで証明書ストアに追加する．

@param  ssl_ctx SSL_CTX へのポインタ
@param  file  証明書チェーンのファイル名（PEM形式）

@return 1: 正常終了
@return 0: ファイルを読めない，証明書が無い，または追加に失敗した．追加に失敗した場合，それ以降の証明書は読まない．
*/
int  ssl_add_chain_file(SSL_CTX* ssl_ctx, char* file)
{
    int ret = 0;
    if (ssl_ctx==NULL || file==NULL) return ret;

    BIO* bio = BIO_new(BIO_s_file());
    if (bio==NULL) return ret;

    if (BIO_read_filename(bio, file)<=0) {
        BIO_free(bio);
        return ret;
    }
    X509* x509 = PEM_read_bio_X509(bio, NULL, NULL, NULL);
    while(x509!=NULL) {
        ret = SSL_CTX_add_extra_chain_cert(ssl_ctx, x509);  // 成功すると x509 は ssl_ctx に所有される
        if (ret!=1) {
            X509_free(x509);
            ret = 0;
            break;
        }
        x509 = PEM_read_bio_X509(bio, NULL, NULL, NULL);
    }
    BIO_free(bio);

    return ret;
}


/**
int  ssl_read_fullchain_cert_file(SSL_CTX* ssl_ctx, char* file)

フルチェーンのファイル（サーバ証明書と中間証明書を内包）から全ての証明書を読み込んで証明書ストアに保存する．

@param  ssl_ctx SSL_CTX へのポインタ
@param  file  フルチェーンの証明書のファイル名（PEM形式）

@return 1: 正常終了
*/
int  ssl_read_fullchain_cert_file(SSL_CTX* ssl_ctx, char* file)
{
    if (ssl_ctx==NULL || file==NULL) return 0;
    return SSL_CTX_use_certificate_chain_file(ssl_ctx, file);
}


#define  SSL_ACCEPT_COUNT_MAX  10

/**
SSL*  ssl_server_socket(int sock, SSL_CTX* ssl_ctx)

SSL/TLS のサーバ用TCPストリームを作成し，ソケットと関連付ける．@n
これに先立って TCPの接続を確立とサーバ証明書を設定して置かなければならない．

@param  sock    SSL通信を行うソケット．sock は accept() の戻り値を使用する．
@param  ssl_ctx SSLコンテキストへのポインタ．

@return SSL用ストリームへのポインタ．エラーの場合は NULLが返る．
        ハンドシェイクが完了しなかった場合（SSL_ERROR_NONE 以外）は，作成した SSL を解放して NULLを返す．

@attention この関数によって取得した SSL* 変数は，ssl_close() でクローズすること．
*/
SSL*  ssl_server_socket(int sock, SSL_CTX* ssl_ctx)
{
    if (ssl_ctx==NULL) return NULL;
    int cnt_max = SSL_ACCEPT_COUNT_MAX;

    SSL* ssl = SSL_new(ssl_ctx);
    if (ssl==NULL) {
        //SSL_CTX_free(ssl_ctx);
        return NULL;
    }

    int ret = SSL_set_fd(ssl, sock);
    if (ret!=1) {
        ssl_close(ssl);
        return NULL;
    }

    int cnt = 0;
    SSL_set_accept_state(ssl);
    do {
        ret = SSL_accept(ssl);
        ret = SSL_get_error(ssl, ret);
        cnt++;
    } while (cnt<=cnt_max && (ret==SSL_ERROR_WANT_READ || ret==SSL_ERROR_WANT_WRITE || ret==SSL_ERROR_SYSCALL));
    
    if (ret!=SSL_ERROR_NONE) {
        SSL_free(ssl);          // ハンドシェイクが完了していないので SSL_shutdown() は呼ばない
        return NULL;
    }

    return ssl;
}


/**
void  ssl_close(SSL* ssl)

SSLストリームをクローズし，使用した変数を開放する．

@param  ssl  クローズする SSL用ストリーム
*/
void  ssl_close(SSL* ssl)
{
    if (ssl!=NULL) {
        //SSL_CTX* p = ssl->ctx;
        SSL_shutdown(ssl);
        SSL_free(ssl);
        //if (p!=NULL) SSL_CTX_free(p);
    }
}


/**
tList*  ssl_get_cert_info(SSL* ssl)

SSLストリームから証明書の情報を得る．これに先立って 接続が connect していないといけない．

@param  ssl  SSL用ストリーム

@return SSLの情報を格納したリストへのポインタ．
        獲得できる情報は，cipher, version, subject, issuer, before, after
        読み取れなかった項目の値は空文字列になる．sslが NULL，またはメモリ不足の場合は NULL
*/
tList*  ssl_get_cert_info(SSL* ssl)
{
    tList* lt;
    tList* lp;
    char* pp;
    char  buf[LBUF];
    X509* x509;
    BIO*  bio;

    if (ssl==NULL) return NULL;

    pp = (char*)SSL_get_cipher(ssl);
    lt = lp = add_tList_node_str(NULL, "cipher", pp);
    if (lt==NULL) return NULL;

    pp = (char*)SSL_get_cipher_version(ssl);
    lp = add_tList_node_str(lp, "version", pp);
    if (lp==NULL) {
        del_tList(&lt);
        return NULL;
    }

    x509 = SSL_get_peer_certificate(ssl); 
    if (x509==NULL) return lt;

    bio = BIO_new(BIO_s_mem());
    if (bio==NULL) {
        X509_free(x509);
        return lt;
    }

    const char* keys[4] = {"subject", "issuer", "before", "after"};
    for (int i=0; i<4 && lp!=NULL; i++) {
        if      (i==0) X509_NAME_print_ex(bio, X509_get_subject_name(x509), 0, XN_FLAG_RFC2253);
        else if (i==1) X509_NAME_print_ex(bio, X509_get_issuer_name(x509), 0, XN_FLAG_RFC2253);
        else if (i==2) ASN1_TIME_print(bio, X509_get_notBefore(x509));
        else           ASN1_TIME_print(bio, X509_get_notAfter(x509));
        if (BIO_gets(bio, buf, LBUF)<=0) buf[0] = '\0';
        (void)BIO_reset(bio);                   // 読み残しを次の項目に混ぜない
        lp = add_tList_node_str(lp, keys[i], buf);
    }

    BIO_free(bio);
    X509_free(x509);

    if (lp==NULL) del_tList(&lt);
    return lt;
}



/////////////////////////////////////////////////////////////////
// SSL communications

/** 
int  ssl_recv(SSL* ssl, char* rmsg, int size)
     
SSL_read()をラッピングした関数．SSL経由でデータを受信する．
     
@param  ssl    SSL用ストリーム
@param  rmsg   受信用データバッファ
@param  size   データバッファのサイズ
     
@retval 1以上  受信したバイト数．
@retval 0      おそらくは相手側がセッションをクローズした．
@retval JBXL_ARGS_ERROR      引数に NULLのデータがある．
@retval JBXL_SSL_RECV_ERROR  受信エラー．

@see tcp_recv() 
*/  
int  ssl_recv(SSL* ssl, char* rmsg, int size)
{
    int cc;

    if (ssl==NULL || rmsg==NULL) return JBXL_ARGS_ERROR;

    memset(rmsg, 0, size);
    cc = SSL_read(ssl, rmsg, size-1);
     
    if (cc<0) cc = JBXL_SSL_RECV_ERROR;
    return cc;
}


/**    
int  ssl_send(SSL* ssl, char* smsg, int size)
     
SSL_write()をラッピングした関数．SSL経由でデータを送る．

データ(smsg)のサイズ sizeに0以下を指定した場合は、smsgは文字列であると見なして,サイズを自動的に計算する．
     
@param  ssl    SSL用ストリーム
@param  smsg   送信するデータ
@param  size   送信するデータ（smsg）のサイズ．サイズが 0以下の場合は smsgは文字列であるとみなす．
     
@retval 0以上 送信バイト数．
@retval JBXL_ARGS_ERROR      引数に NULLのデータがある．
@retval JBXL_SSL_SEND_ERROR  送信エラー．

@see also tcp_send()
*/
int  ssl_send(SSL* ssl, char* smsg, int size)
{
    int cc;

    if (ssl==NULL || smsg==NULL) return JBXL_ARGS_ERROR;

    if (size<=0) size = strlen(smsg);
    cc = SSL_write(ssl, smsg, size);
    
    if (cc<0) cc = JBXL_SSL_SEND_ERROR;
    return cc;
}


/**    
int  ssl_recv_wait(int sock, SSL* ssl, char* mesg, int sz, int tm)
      
SSL経由でデータを受信する．

タイムアウトの設定が可能．タイムアウトに 0を指定した場合, recv_wait()
関数を呼び出した時点で読み込み可能データがなければすぐにタイムアウト
となる (JBXL_NET_RECV_TIMEOUTが返る)．
   
@param  sock    ソケット記述子
@param  ssl     SSL用ストリーム
@param  mesg    受信用データバッファ
@param  sz      データバッファのサイズ
@param  tm      タイムアウト時間．秒単位．
   
@retval 1以上  受信したバイト数．
@retval 0      おそらくは相手側がセッションをクローズした．
@retval JBXL_ARGS_ERROR       引数に NULLのデータがある．
@retval JBXL_SSL_RECV_ERROR   受信エラー．
@retval JBXL_NET_RECV_TIMEOUT タイムアウト．

@see tcp_recv_wait() 
*/
int  ssl_recv_wait(int sock, SSL* ssl, char* mesg, int sz, int tm)
{
    int  cc;
                 
    if (ssl==NULL || mesg==NULL) return JBXL_ARGS_ERROR;

    //memset(mesg, 0, sz);
    if (SSL_pending(ssl)>0 || recv_wait(sock, tm)) {     // SSL内部に復号済みのデータがあればソケットを待たない
        cc = ssl_recv(ssl, mesg, sz);
        //if (cc<=0) DEBUG_MODE PRINT_MESG("SSL_RECV_WAIT: Session Closed.\n");
    }
    else {
        //DEBUG_MODE PRINT_MESG("SSL_RECV_WAIT: Time Out. (%ds)\n", tm);
        return JBXL_NET_RECV_TIMEOUT;
    }
    
    return cc;
}


/**    
int  ssl_send_mesgln(SSL* ssl, char* mesg)
      
SSLメッセージ(文字列)に改行(@\r@\n)を付け加えて送信する．
   
@param  ssl    SSL用ストリーム
@param  mesg   送信用メッセージ
   
@retval 0以上 送信バイト数（改行を含む）．
@retval JBXL_ARGS_ERROR      引数に NULLのデータがある．
@retval JBXL_SSL_SEND_ERROR  送信失敗．
*/    
int  ssl_send_mesgln(SSL* ssl, char* mesg)
{  
    int   cc, sz;
    char* buf;
    
    if (ssl==NULL || mesg==NULL) return JBXL_ARGS_ERROR;

    sz = strlen(mesg) + 3;    // for CR+LF+0x00 
    buf = (char*)malloc(sz);
    if (buf==NULL) return JBXL_MALLOC_ERROR;
    
    strncpy(buf, mesg, sz);
    memcpy(buf+sz-3, "\r\n", 3);
    cc = ssl_send(ssl, buf, strlen(buf));
    
    free(buf);
    return cc;
}


/**
int  ssl_recv_mstream(int sock, SSL* ssl, char* mesg, int sz, mstream* sb, int tm)

SSL/TSL経由でメッセージを受信する．

受信メッセージはメッセージストリーム バッファに一旦バッファリングされ，この関数により一行ずつ読み出される．
mesgには最大 sz-1文字が格納される．もし，バッファ中の一行のデータが sz-1より大きい場合は，はみ出した部分は捨てられる．

mesgに格納される時，行中の改行コードは削除され，行末には必ず '@\0' が入る．
タイムアウトの設定が可能でタイムアウトに 0を指定した場合, 呼び出した時点で
読み込み可能データがなければすぐにタイムアウトとなる (JBXL_NET_RECV_TIMEOUT が返る)．
メッセージストリームのバッファ部が確保されていない場合は，最初に呼び出された時点で確保される．

一旦この関数を使用して，受信データをバッファリングしたら，ソケットをクローズするまで，
読み取りには必ず同じストリームを使用してこの関数を呼び出さばけ
ればならない．そうで無い場合は受信データの整合性は保証されない．

@param  sock    ソケット記述子
@param  ssl     SSL用ストリーム
@param  mesg    受信用データバッファ．予め十分なメモリ領域を確保しておく．
@param  sz      データバッファのサイズ
@param  sb      リングバッファ型のストリームバッファ．バッファ部が確保さえていなければ，自動的に確保される．
@param  tm      タイムアウト時間．秒単位．

@retval 1以上  mesgに格納したメッセージのバイト数．
@retval 0      おそらくは相手側がセッションをクローズした．
@retval JBXL_SSL_RECV_ERROR     受信エラー．
@retval JBXL_ARGS_ERROR         引数に NULLのデータがある．
@retval JBXL_MALLOC_ERROR       メッセージバッファ部が無いので確保しようとしたが，確保に失敗した．
@retval JBXL_NET_BUF_ERROR      メッセージバッファにデータは存在するはずだが，原因不明の理由により獲得に失敗した．
@retval JBXL_NET_BUFSZ_ERROR    メッセージバッファ中のデータの長さが，mesgの長さより大きい．はみ出した部分は捨てられた．
@retval JBXL_NET_RECV_TIMEOUT   タイムアウト．
*/
int  ssl_recv_mstream(int sock, SSL* ssl, char* mesg, int sz, mstream* sb, int tm)
{
    int  cc;
    unsigned char* pp;

    if (ssl==NULL) return JBXL_ARGS_ERROR;
    if (mesg==NULL || sb==NULL) return JBXL_ARGS_ERROR;
    //memset(mesg, 0, sz);

    if (sb->buf==NULL) {
        *sb = make_mstream(RECVBUFSZ);
        if (sb->buf==NULL) return JBXL_MALLOC_ERROR;
    }

    while (sb->datano==0) {
        cc = ssl_recv_wait(sock, ssl, mesg, sz, tm);
        if (cc<=0) return cc;
        put_mstream(sb, (unsigned char*)mesg);
        //memset(mesg, 0, sz);
    }

    pp = get_mstream(sb);
    if (pp==NULL) return JBXL_NET_BUF_ERROR;
    if (strlen((const char*)pp)>=(unsigned int)sz) {
        memcpy(mesg, pp, sz-1);
        free(pp);
        return JBXL_NET_BUFSZ_ERROR;
    }
    memcpy(mesg, pp, strlen((const char*)pp));

    free(pp);
    return strlen(mesg);
}



/////////////////////////////////////////////////////////////////
// SSL with Buffer

/**
int  ssl_recv_Buffer(SSL* ssl, Buffer* str)

SSL経由でデータを受信する．バッファリングなし．

@param  ssl     SSL用ストリーム
@param  str     受信用データバッファ．予めメモリを確保しておく．

@retval 1以上  受信したバイト数．
@retval 0      おそらくは相手側がセッションをクローズした．正常切断
@retval JBXL_ARGS_ERROR      引数に NULLのデータがある．
@retval JBXL_SSL_RECV_ERROR  受信エラー．
*/
int  ssl_recv_Buffer(SSL* ssl, Buffer* str)
{
    int cc;

    if (ssl==NULL || str==NULL || str->buf==NULL) return JBXL_ARGS_ERROR;

    memset(str->buf, 0, str->bufsz);
    str->vldsz = 0;
    str->state = JBXL_NORMAL;

    cc = SSL_read(ssl, str->buf, str->bufsz-1);
    if (cc>=0) str->vldsz = cc;
    else  cc = JBXL_SSL_RECV_ERROR;
    
    return cc;
}


/**
int  ssl_send_Buffer(SSL* ssl, Buffer* str)

SSL経由でデータを送信する．

@param  ssl    SSL用ストリーム
@param  str    送信用データバッファ．

@retval 0以上 送信バイト数．
@retval JBXL_ARGS_ERROR      引数に NULLのデータがある．
@retval JBXL_SSL_SEND_ERROR  送信失敗．
*/
int  ssl_send_Buffer(SSL* ssl, Buffer* str)
{
    int cc;

    if (ssl==NULL || str==NULL || str->buf==NULL) return JBXL_ARGS_ERROR;

    if (str->vldsz<0) str->vldsz = strlen((const char*)str->buf);
    cc = SSL_write(ssl, str->buf, str->vldsz);

    if (cc<0) cc = JBXL_SSL_SEND_ERROR;
    return cc;
}


/**
int  ssl_recv_Buffer_wait(int sock, SSL* ssl, Buffer* str, int tm)

SSL経由でデータを受信する．

タイムアウトの設定が可能．タイムアウトに 0を指定した場合, recv_wait()
関数を呼び出した時点で読み込み可能データがなければすぐにタイムアウト
となる (JBXL_NET_RECV_TIMEOUTが返る)．

@param  sock    ソケット記述子
@param  ssl     SSL用ストリーム
@param  str     受信用データバッファ．予めメモリを確保しておく．
@param  tm      タイムアウト時間．秒単位．

@retval 1以上  受信したバイト数．
@retval 0      おそらくは相手側がセッションをクローズした．
@retval JBXL_ARGS_ERROR        引数に NULLのデータがある．
@retval JBXL_SSL_RECV_ERROR    受信エラー．
@retval JBXL_NET_RECV_TIMEOUT  タイムアウト．
*/
int  ssl_recv_Buffer_wait(int sock, SSL* ssl, Buffer* str, int tm)
{
    int cc;

    if (ssl==NULL || str==NULL || str->buf==NULL) return JBXL_ARGS_ERROR;

    //memset(str->buf, 0, str->bufsz);
    str->vldsz = 0;
    cc = ssl_recv_wait(sock, ssl, (char*)str->buf, str->bufsz, tm);
    if (cc>=0) str->vldsz = cc;

    return cc;
}


/**
int  ssl_send_sBuffer(SSL* ssl, Buffer* str)

SSL経由で文字列データを送信する．

@param  ssl    SSL用ストリーム
@param  str    送信用メッセージバッファ．

@retval 0以上 送信バイト数．
@retval JBXL_ARGS_ERROR      引数に NULLのデータがある．
@retval JBXL_SSL_SEND_ERROR  送信失敗．
*/
int  ssl_send_sBuffer(SSL* ssl, Buffer* str)
{
    int cc;

    if (ssl==NULL || str==NULL || str->buf==NULL) return JBXL_ARGS_ERROR;

    cc = SSL_write(ssl, str->buf, strlen((const char*)str->buf));

    if (cc<0) cc = JBXL_SSL_SEND_ERROR;
    return cc;
}


/**
int  ssl_send_sBufferln(SSL* ssl, Buffer* str)

SSLメッセージ(文字列)に改行(@\r@\n)を付け加えて送信する．

@param  ssl    SSL用ストリーム
@param  str    送信用メッセージバッファ．

@retval 0以上 送信バイト数（改行を含む）．
@retval JBXL_ARGS_ERROR      引数に NULLのデータがある．
@retval JBXL_SSL_SEND_ERROR  送信失敗．
*/
int  ssl_send_sBufferln(SSL* ssl, Buffer* str)
{
    int    cc;
    Buffer buf;

    if (ssl==NULL || str==NULL || str->buf==NULL) return JBXL_ARGS_ERROR;

    buf = dup_Buffer(*str);
    cat_s2Buffer("\r\n", &buf);
    cc = SSL_write(ssl, buf.buf, strlen((const char*)buf.buf));
    free_Buffer(&buf);

    if (cc<0) cc = JBXL_SSL_SEND_ERROR;
    return cc;
}


/**
int  ssl_recv_mstream_Buffer(int sock, SSL* ssl, Buffer* mesg, mstream* sb, int tm)

SSL経由でメッセージを受信する．@n
受信メッセージはメッセージストリームに一旦バッファリングされ，この関数により一行ずつ読み出される．

mesgに格納される時，行中の改行コードは削除され，行末には必ず '@\0' が入る．
タイムアウトの設定が可能でタイムアウトに 0を指定した場合, 呼び出した時点で
読み込み可能データがなければすぐにタイムアウトとなる (JBXL_NET_RECV_TIMEOUT が返る)．
メッセージストリームのバッファ部が確保されていない場合は，最初に呼び出された時点で
確保される．

一旦この関数を使用して，受信データをバッファリングしたら，ソケットをクローズするまで，
読み取りには必ず同じストリームを使用してこの関数を呼び出さばければならない．
そうで無い場合は受信データの整合性は保証されない．

@param  sock    ソケット記述子
@param  ssl     SSL用ストリーム
@param  mesg    受信用データバッファ．バッファ部を確保する必要はない．
                新しいバッファで上書きされ，元のバッファ部は解放されないので，init_Buffer() で初期化した変数を渡すこと．
                エラーの場合は mesg->buf==NULL になる．
@param  sb      メッセージバッファ（リング型のストリームバッファ）．バッファ部が確保さえていなければ，自動的に確保される．
@param  tm      タイムアウト時間．秒単位．

@retval 1以上  mesgに格納したメッセージのバイト数．
@retval 0      おそらくは相手側がセッションをクローズした．
@retval JBXL_SSL_RECV_ERROR    受信エラー．
@retval JBXL_ARGS_ERROR        引数に NULLのデータがある．
@retval JBXL_MALLOC_ERROR      メッセージバッファ部が無いので確保しようとしたが，確保に失敗した．
@retval JBXL_NET_BUF_ERROR     メッセージバッファにデータは存在するはずだが，原因不明の理由により獲得に失敗した．
@retval JBXL_NET_RECV_TIMEOUT  タイムアウト．
*/
int  ssl_recv_mstream_Buffer(int sock, SSL* ssl, Buffer* mesg, mstream* sb, int tm)
{
    int    cc;
    unsigned char* pp;

    if (ssl==NULL) return JBXL_ARGS_ERROR;
    if (mesg==NULL || sb==NULL) return JBXL_ARGS_ERROR;
    *mesg = make_Buffer(LBUF);                  // mesg の元のバッファ部は解放しない（tcp_recv_mstream_Buffer() と同じ）
    if (mesg->buf==NULL) return JBXL_MALLOC_ERROR;

    if (sb->buf==NULL) {
        *sb = make_mstream(RECVBUFSZ);
        if (sb->buf==NULL) {
            free_Buffer(mesg);
            return JBXL_MALLOC_ERROR;
        }
    }

    while (sb->datano==0) {
        cc = ssl_recv_Buffer_wait(sock, ssl, mesg, tm);
        if (cc<=0) {
            free_Buffer(mesg);
            return cc;
        }
        put_mstream(sb, mesg->buf);
        clear_Buffer(mesg);
    }

    pp = get_mstream(sb);
    if (pp==NULL) {
        free_Buffer(mesg);
        return JBXL_NET_BUF_ERROR;
    }
    cc = copy_s2Buffer((char*)pp, mesg);
    free(pp);
    if (cc<0) {
        free_Buffer(mesg);
        return JBXL_MALLOC_ERROR;
    }

    return mesg->vldsz;
}


/**
int  ssl_recv_lines_Buffer(int sock, SSL* ssl, Buffer* mesg, int tm)

SSL経由でメッセージを受信する．複数行分（\nで終わることが保証される）のデータを
取り出さすことのできる簡易バッファ機能付き．ここからさらに一行分のデータを取り出すには，get_line() などを使用する．

ネットワークより直接一行づつ取り出すには，tcp_recv_mstream_Buffer() を使うほうが良い．

@param  sock    ソケット記述子
@param  ssl     SSL用ストリーム
@param  *mesg   受信用データバッファ．予めメモリを確保しておく．
@param  tm      タイムアウト時間．秒単位．

@retval 1以上  受信されたバイト数．
@retval 0      おそらくは相手側がセッションをクローズした．
@retval JBXL_ARGS_ERROR        引数に NULLのデータがある．
@retval JBXL_SSL_RECV_ERROR    受信エラー．
@retval JBXL_ARGS_ERROR        buf がNULL
@retval JBXL_NET_RECV_TIMEOUT  タイムアウト．

@bug 受信データが必ずLFで終わることが保障されている場合にしか使用できない．つまり汎用的には「使えない」
@see tcp_recv_mstream_Buffer() 
*/
int  ssl_recv_lines_Buffer(int sock, SSL* ssl, Buffer* mesg, int tm)
{
    int    cc;
    Buffer buf;

    if (ssl==NULL || mesg==NULL || mesg->buf==NULL) return JBXL_ARGS_ERROR;
    buf = make_Buffer(LBUF);
    if (buf.buf==NULL) return JBXL_MALLOC_ERROR;

    cc = ssl_recv_Buffer_wait(sock, ssl, &buf, tm);
    while (cc>0) {
        if (cat_Buffer(&buf, mesg)<0) {
            cc = JBXL_MALLOC_ERROR;
            break;
        }
        if (buf.buf[cc-1]==CHAR_LF) break;
        clear_Buffer(&buf);
        cc = ssl_recv_Buffer_wait(sock, ssl, &buf, tm);
    }
    free_Buffer(&buf);
        
    if (cc<=0) {
        free_Buffer(mesg);
        return cc;
    }

    return mesg->vldsz;
}



/////////////////////////////////////////////////////////////////
// SSL / TCP compati communications

/**    
int  ssl_tcp_recv(int sock, SSL* ssl, char* rmsg, int size)
     
sslが NULLでなければSSLで受信を行い，NULLならば通常のソケットで受信を行う．
     
@param  sock    ソケット記述子
@param  ssl     SSL用ストリーム
@param  rmsg    受信用データバッファ
@param  size    データバッファのサイズ
     
@retval 1以上  受信したバイト数．
@retval 0      おそらくは相手側がセッションをクローズした．
@retval JBXL_ARGS_ERROR        引数に NULLのデータがある．
@retval JBXL_SSL_RECV_ERROR    受信エラー．
@retval JBXL_NET_RECV_TIMEOUT  タイムアウト．

@see tcp_recv() 
*/  
int  ssl_tcp_recv(int sock, SSL* ssl, char* rmsg, int size)
{
    int cc;

    if (rmsg==NULL) return JBXL_ARGS_ERROR;
    memset(rmsg, 0, size);
    
    if (ssl!=NULL) cc = SSL_read(ssl, rmsg, size-1);
    else           cc = recv(sock, rmsg, size-1, 0);
     
    if (cc<0) cc = JBXL_SSL_RECV_ERROR;
    return cc;
}


/**    
int  ssl_tcp_send(int sock, SSL* ssl, char* smsg, int size)
     
sslが NULLでなければSSLで送信を行い，NULLならば通常のソケットで送信を行う．

データ(smsg)のサイズ sizeに0以下を指定した場合は、smsgは文字列であると見なして,サイズを自動的に計算する．
     
@param  sock   ソケット記述子
@param  ssl    SSL用ストリーム
@param  smsg   送信するデータ
@param  size   送信するデータ（smsg）のサイズ．サイズが 0以下の場合は smsgは文字列であるとみなす．
     
@retval 0以上 送信バイト数．
@retval JBXL_ARGS_ERROR      引数に NULLのデータがある．
@retval JBXL_SSL_SEND_ERROR  失敗した．

@see tcp_send() 
*/
int  ssl_tcp_send(int sock, SSL* ssl, char* smsg, int size)
{
    int cc;

    if (smsg==NULL) return JBXL_ARGS_ERROR;

    if (size<=0) size = strlen(smsg);
    if (ssl!=NULL) cc = SSL_write(ssl, smsg, size);
    else           cc = send(sock, smsg, size, 0);
    
    if (cc<0) cc = JBXL_SSL_SEND_ERROR;
    return cc;
}


/**    
int  ssl_tcp_recv_wait(int sock, SSL* ssl, char* mesg, int sz, int tm)
      
sslが NULLでなければ，SSL経由でデータを受信する．sslがNULLなら通常のソケットで受信する．

バイナリ受信も可．タイムアウトの設定が可能．タイムアウトに 0を指定した場合, 
recv_wait()関数を呼び出した時点で読み込み可能データがなければすぐにタイムアウト
となる (JBXL_NET_RECV_TIMEOUTが返る)．
   
@param  sock    ソケット記述子
@param  ssl     SSL用ストリーム
@param  mesg    受信用データバッファ
@param  sz      データバッファのサイズ
@param  tm      タイムアウト時間．秒単位．
   
@retval 1以上  受信したバイト数．
@retval 0      おそらくは相手側がセッションをクローズした．
@retval JBXL_ARGS_ERROR        引数に NULLのデータがある．
@retval JBXL_SSL_RECV_ERROR    受信エラー．
@retval JBXL_NET_RECV_TIMEOUT  タイムアウト．

@see tcp_recv_wait() 
*/  
int  ssl_tcp_recv_wait(int sock, SSL* ssl, char* mesg, int sz, int tm)
{
    int  cc;
 
    if (mesg==NULL) return JBXL_ARGS_ERROR;

    if ((ssl!=NULL && SSL_pending(ssl)>0) || recv_wait(sock, tm)) {    // SSL内部に復号済みのデータがあればソケットを待たない
        cc = ssl_tcp_recv(sock, ssl, mesg, sz);
        //if (cc<=0) DEBUG_MODE PRINT_MESG("SSL_TCP_RECV_WAIT: Session Closed. ret = %d. (%ds)\n", cc, tm);
    }
    else {
        //DEBUG_MODE PRINT_MESG("SSL_TCP_RECV_WAIT: Time Out. (%ds)\n", tm);
        return JBXL_NET_RECV_TIMEOUT;
    }

    return cc;
}


/**    
int  ssl_tcp_send_mesgln(int sock, SSL* ssl, char* mesg)
      
SSL or TCPメッセージ(文字列)に改行(@\r@\n)を付け加えて送信する．
   
@param  sock   ソケット記述子
@param  ssl    SSL用ストリーム
@param  mesg   送信用メッセージ
   
@retval 0以上 送信バイト数（改行を含む）．
@retval JBXL_ARGS_ERROR      引数に NULLのデータがある．
@retval JBXL_SSL_SEND_ERROR  送信失敗．
@retval JBXL_MALLOC_ERROR    メモリエラー．
*/    
int  ssl_tcp_send_mesgln(int sock, SSL* ssl, char* mesg)
{  
    int   cc, sz;
    char* buf;
    
    if (mesg==NULL) return JBXL_ARGS_ERROR;

    sz = strlen(mesg) + 3;    // for CR+LF+0x00 
    buf = (char*)malloc(sz);
    if (buf==NULL) return JBXL_MALLOC_ERROR;
    
    strncpy(buf, mesg, sz);
    memcpy(buf+sz-3, "\r\n", 3);
    cc = ssl_tcp_send(sock, ssl, buf, strlen(buf));
    
    free(buf);
    return cc;
}


/**
int  ssl_tcp_recv_mstream(int sock, SSL* ssl, char* mesg, int sz, mstream* sb, int tm)

SSL/TSL/TCP経由でメッセージを受信する．
 
受信メッセージはメッセージストリーム バッファに一旦バッファリングされ，この関数により一行ずつ読み出される．
mesgには最大 sz-1文字が格納される．もし，バッファ中の一行のデータが sz-1より大きい場合は，
はみ出した部分は捨てられる．

mesgに格納される時，行中の改行コードは削除され，行末には必ず '@\0' が入る．
タイムアウトの設定が可能でタイムアウトに 0を指定した場合, 呼び出した時点で
読み込み可能データがなければすぐにタイムアウトとなる (JBXL_NET_RECV_TIMEOUT が返る)．
メッセージストリームのバッファ部が確保されていない場合は，最初に呼び出された時点で確保される．

一旦この関数を使用して，受信データをバッファリングしたら，ソケットをクローズするまで，
読み取りには必ず同じストリームを使用してこの関数を呼び出さばければならない．
そうで無い場合は受信データの整合性は保証されない．

@param  sock   ソケット記述子
@param  ssl    SSL用ストリーム
@param  mesg   受信用データバッファ．予め十分なメモリ領域を確保しておく．
@param  sz     データバッファのサイズ
@param  sb     リングバッファ型のストリームバッファ．バッファ部が確保さえていなければ，自動的に確保される．
@param  tm     タイムアウト時間．秒単位．

@retval 1以上 mesgに格納したメッセージのバイト数．
@retval 0     おそらくは相手側がセッションをクローズした．
@retval JBXL_SSL_RECV_ERROR    受信エラー．
@retval JBXL_ARGS_ERROR        引数に NULLのデータがある．
@retval JBXL_MALLOC_ERROR      メッセージバッファ部が無いので確保しようとしたが，確保に失敗した．
@retval JBXL_NET_BUF_ERROR     メッセージバッファにデータは存在するはずだが，原因不明の理由により獲得に失敗した．
@retval JBXL_NET_BUFSZ_ERROR   メッセージバッファ中のデータの長さが，mesgの長さより大きい．はみ出した部分は捨てられた．
@retval JBXL_NET_RECV_TIMEOUT  タイムアウト．
*/
int  ssl_tcp_recv_mstream(int sock, SSL* ssl, char* mesg, int sz, mstream* sb, int tm)
{
    int  cc;
    unsigned char* pp;

    if (mesg==NULL || sb==NULL) return JBXL_ARGS_ERROR;
    //memset(mesg, 0, sz);

    if (sb->buf==NULL) {
        *sb = make_mstream(RECVBUFSZ);
        if (sb->buf==NULL) return JBXL_MALLOC_ERROR;
    }

    while (sb->datano==0) {
        cc = ssl_tcp_recv_wait(sock, ssl, mesg, sz, tm);
        if (cc<=0) return cc;
        put_mstream(sb, (unsigned char*)mesg);
        //memset(mesg, 0, sz);
    }

    pp = get_mstream(sb);
    if (pp==NULL) return JBXL_NET_BUF_ERROR;
    if (strlen((const char*)pp)>=(unsigned int)sz) {
        memcpy(mesg, pp, sz-1);
        free(pp);
        return JBXL_NET_BUFSZ_ERROR;
    }
    memcpy(mesg, pp, strlen((const char*)pp));

    free(pp);
    return strlen(mesg);
}


/**
int  ssl_tcp_recv_Buffer(int sock, SSL* ssl, Buffer* str)

SSL or TCP経由でデータを受信する．バッファリングなし．

@param  sock   ソケット記述子
@param  ssl    SSL用ストリーム
@param  str    受信用データバッファ．予めメモリを確保しておく．

@retval 1以上  受信バイト数．
@retval 0      正常切断
@retval JBXL_ARGS_ERROR      引数に NULLのデータがある．
@retval JBXL_SSL_RECV_ERROR  受信失敗．
*/
int  ssl_tcp_recv_Buffer(int sock, SSL* ssl, Buffer* str)
{
    int cc;

    if (str==NULL || str->buf==NULL) return JBXL_ARGS_ERROR;

    memset(str->buf, 0, str->bufsz);
    str->vldsz = 0;
    str->state = JBXL_NORMAL;

    if (ssl!=NULL) cc = SSL_read(ssl, str->buf, str->bufsz-1);
    else           cc = recv(sock, str->buf, str->bufsz-1, 0);

    if (cc>=0) str->vldsz = cc;
    else  cc = JBXL_SSL_RECV_ERROR;
    return cc;
}


/**
int  ssl_tcp_send_Buffer(int sock, SSL* ssl, Buffer* str)

SSL or TCP経由でデータを送信する．

@param  sock   ソケット記述子
@param  ssl    SSL用ストリーム
@param  str    送信用データバッファ．

@retval 0以上 送信バイト数．
@retval JBXL_ARGS_ERROR      引数に NULLのデータがある．
@retval JBXL_SSL_SEND_ERROR  送信失敗．
*/
int  ssl_tcp_send_Buffer(int sock, SSL* ssl, Buffer* str)
{
    int cc;

    if (str==NULL || str->buf==NULL) return JBXL_ARGS_ERROR;

    if (str->vldsz<0) str->vldsz = strlen((const char*)str->buf);
    if (ssl!=NULL) {
        cc = SSL_write(ssl, str->buf, str->vldsz);
    }
    else {
        cc = send(sock, str->buf, str->vldsz, 0);
    }

    if (cc<0) cc = JBXL_SSL_SEND_ERROR;
    return cc;
}


/**
int  ssl_tcp_recv_Buffer_wait(int sock, SSL* ssl, Buffer* str, int tm)

SSL or TCP経由でデータを受信する．

タイムアウトの設定が可能．タイムアウトに 0を指定した場合, recv_wait()
関数を呼び出した時点で読み込み可能データがなければすぐにタイムアウト
となる (JBXL_NET_RECV_TIMEOUTが返る)．

@param  sock   ソケット記述子
@param  ssl    SSL用ストリーム
@param  str    受信用データバッファ．予めメモリを確保しておく．
@param  tm     タイムアウト時間．秒単位．

@retval 1以上 受信したバイト数．
@retval 0       おそらくは相手側がセッションをクローズした．
@retval JBXL_ARGS_ERROR       引数に NULLのデータがある．
@retval JBXL_SSL_RECV_ERROR   受信エラー．
@retval JBXL_NET_RECV_TIMEOUT タイムアウト．
*/
int  ssl_tcp_recv_Buffer_wait(int sock, SSL* ssl, Buffer* str, int tm)
{
    int cc;

    if (str==NULL || str->buf==NULL) return JBXL_ARGS_ERROR;

    str->vldsz = 0;
    cc = ssl_tcp_recv_wait(sock, ssl, (char*)str->buf, str->bufsz, tm);
    if (cc>=0) str->vldsz = cc;

    //PRINT_MESG("ssl_tcp_recv_Buffer_wait : %s\n", (char*)str->buf);
    return cc;
}


/**
static int  _ssl_tcp_recv_Buffer_tosize(int sock, SSL* ssl, Buffer* str, Buffer* mod, int size, int tm, int waitflg)

ssl_tcp_recv_Buffer_tosize() と ssl_tcp_recv_Buffer_tosize_wait() の共通処理．waitflg が FALSE なら待ち時間を指定しない．
Lib/xtools.c の _tcp_recv_Buffer_tosize() と同じ規則で処理する．
*/
static int  _ssl_tcp_recv_Buffer_tosize(int sock, SSL* ssl, Buffer* str, Buffer* mod, int size, int tm, int waitflg)
{
    int cc, sz;
    int modon = FALSE;

    if (str==NULL || str->buf==NULL || size<0) return JBXL_ARGS_ERROR;
    if (mod!=NULL && mod->buf!=NULL) modon = TRUE;

    if (modon) memset(mod->buf, 0, mod->bufsz);
    Buffer buf = make_Buffer(RECVBUFSZ);
    if (buf.buf==NULL) return JBXL_MALLOC_ERROR;

    // 既存データの長さは cat_Buffer() と同じ規則で求める（vldsz<0 なら文字列として扱う）
    sz = str->vldsz<0 ? (int)strlen((const char*)str->buf) : str->vldsz;
    while (sz<size) {
        if (!waitflg) cc = ssl_tcp_recv_Buffer(sock, ssl, &buf);
        else          cc = ssl_tcp_recv_Buffer_wait(sock, ssl, &buf, tm);
        if (cc>0) {
            int ret = cat_Buffer(&buf, str);
            if (ret<0) {                // 追加に失敗した場合は，受信サイズを進めずにエラーを返す
                sz = ret;
                break;
            }
            sz = ret;                   // 追加後の実際のデータ長（str->vldsz）
        }
        else {
            if (cc<0) sz = cc;
            break;
        }
    }
    free_Buffer(&buf);

    if (sz>size && modon) {
        int ret = copy_b2Buffer((void*)(str->buf+size), mod, sz-size);
        if (ret<0) return ret;          // 超過分を退避できなかった場合は str を切り詰めない
        str->vldsz = size;
        str->buf[size] = '\0';
    }
    return sz;
}


/**
int  ssl_tcp_recv_Buffer_tosize(int sock, SSL* ssl, Buffer* str, Buffer* mod, int size)

SSL or TCP経由でデータを 現データと合わせて size バイトまで受信する．

@param  sock   ソケット記述子
@param  ssl    SSL用ストリーム
@param  str    受信用データバッファ．予めメモリを確保しておく．
@param  mod    size 以上受信した場合はここに保存する．予めメモリを確保しておく．NULL でも OK
@param  size   目標バイト数．

@retval 1以上  受信バイト数．
@retval 0      正常切断
@retval JBXL_ARGS_ERROR      引数に NULLのデータがある．または size が負．
@retval JBXL_MALLOC_ERROR    メモリの確保に失敗した．
@retval JBXL_SSL_RECV_ERROR  受信失敗．

size を超えて受信した分は mod に移し，str は size バイトに切り詰める．mod に移せなかった場合は str を切り詰めずにエラーを返す．
*/
int  ssl_tcp_recv_Buffer_tosize(int sock, SSL* ssl, Buffer* str, Buffer* mod, int size)
{
    return _ssl_tcp_recv_Buffer_tosize(sock, ssl, str, mod, size, 0, FALSE);
}


/**
int  ssl_tcp_recv_Buffer_tosize_wait(int sock, SSL* ssl, Buffer* str, Buffer* mod, int size, int tm)

SSL or TCP経由でデータを 現データと合わせて size バイトまで受信する．

タイムアウトの設定が可能．タイムアウトに 0を指定した場合, recv_wait()
関数を呼び出した時点で読み込み可能データがなければすぐにタイムアウト
となる (JBXL_NET_RECV_TIMEOUTが返る)．

@param  sock   ソケット記述子
@param  ssl    SSL用ストリーム
@param  str    受信用データバッファ．予めメモリを確保しておく．
@param  mod    size 以上受信した場合はここに保存する．予めメモリを確保しておく．NULL でも OK
@param  size   目標バイト数．
@param  tm     タイムアウト時間．秒単位．

@retval 1以上 受信したバイト数．
@retval 0       おそらくは相手側がセッションをクローズした．
@retval JBXL_ARGS_ERROR       引数に NULLのデータがある．または size が負．
@retval JBXL_MALLOC_ERROR     メモリの確保に失敗した．
@retval JBXL_SSL_RECV_ERROR   受信エラー．
@retval JBXL_NET_RECV_TIMEOUT タイムアウト．

size を超えて受信した分は mod に移し，str は size バイトに切り詰める．mod に移せなかった場合は str を切り詰めずにエラーを返す．
*/
int  ssl_tcp_recv_Buffer_tosize_wait(int sock, SSL* ssl, Buffer* str, Buffer* mod, int size, int tm)
{
    return _ssl_tcp_recv_Buffer_tosize(sock, ssl, str, mod, size, tm, TRUE);
}


/**
int  ssl_tcp_send_sBuffer(int sock, SSL* ssl, Buffer* str)

SSL or TCP経由で文字列データを送信する．

@param  sock   ソケット記述子
@param  ssl    SSL用ストリーム
@param  str    送信用データバッファ．

@retval 0以上 送信バイト数．
@retval JBXL_ARGS_ERROR      引数に NULLのデータがある．
@retval JBXL_SSL_SEND_ERROR  送信失敗．
*/
int  ssl_tcp_send_sBuffer(int sock, SSL* ssl, Buffer* str)
{
    int cc;

    if (str==NULL || str->buf==NULL) return JBXL_ARGS_ERROR;

    if (ssl!=NULL) cc = SSL_write(ssl, str->buf, strlen((const char*)str->buf));
    else           cc = send(sock, str->buf, strlen((const char*)str->buf), 0);

    if (cc<0) cc = JBXL_SSL_SEND_ERROR;
    return cc;
}


/**
int  ssl_tcp_send_sBufferln(int sock, SSL* ssl, Buffer* str)

SSL or TCPメッセージ(文字列)に改行(@\r@\n)を付け加えて送信する．

@param  sock   ソケット記述子
@param  ssl    SSL用ストリーム
@param  str    送信用メッセージバッファ．

@retval  0以上 送信バイト数(含む改行)．
@retval JBXL_ARGS_ERROR      引数に NULLのデータがある．
@retval JBXL_SSL_SEND_ERROR  送信失敗．
*/
int  ssl_tcp_send_sBufferln(int sock, SSL* ssl, Buffer* str)
{
    int    cc;
    Buffer buf;

    if (str==NULL || str->buf==NULL) return JBXL_ARGS_ERROR;

    buf = dup_Buffer(*str);
    cat_s2Buffer("\r\n", &buf);

    if (ssl!=NULL) cc = SSL_write(ssl, buf.buf, strlen((const char*)buf.buf));
    else           cc = send(sock, buf.buf, strlen((const char*)buf.buf), 0);

    free_Buffer(&buf);

    if (cc<0) cc = JBXL_SSL_SEND_ERROR;
    return cc;
}


/**
int  ssl_tcp_recv_mstream_Buffer(int sock, SSL* ssl, Buffer* mesg, mstream* sb, int tm)

SSL or TCP経由でメッセージを受信する．受信メッセージはメッセージストリーム
に一旦バッファリングされ，この関数により一行ずつ読み出される．

mesgに格納される時，行中の改行コードは削除され，行末には必ず '@\0' が入る．
タイムアウトの設定が可能でタイムアウトに 0を指定した場合, 呼び出した時点で
読み込み可能データがなければすぐにタイムアウトとなる (JBXL_NET_RECV_TIMEOUT が返る)．
メッセージストリームのバッファ部が確保されていない場合は，最初に呼び出された時点で確保される．

一旦この関数を使用して，受信データをバッファリングしたら，ソケットを
クローズするまで，読み取りには必ず同じストリームを使用してこの関数を呼び出さばけ
ればならない．そうで無い場合は受信データの整合性は保証されない．

@param  sock    ソケット記述子
@param  ssl     SSL用ストリーム
@param  mesg    受信用データバッファ．バッファ部を確保する必要はない．
                新しいバッファで上書きされ，元のバッファ部は解放されないので，init_Buffer() で初期化した変数を渡すこと．
                エラーの場合は mesg->buf==NULL になる．
@param  sb      メッセージバッファ（リング型のストリームバッファ）．バッファ部が確保さえていなければ，自動的に確保される．
@param  tm      タイムアウト時間．秒単位．

@retval 1以上  mesgに格納したメッセージのバイト数．
@retval 0      おそらくは相手側がセッションをクローズした．
@retval JBXL_SSL_RECV_ERROR    受信エラー．
@retval JBXL_ARGS_ERROR        引数に NULLのデータがある．
@retval JBXL_MALLOC_ERROR      メッセージバッファ部が無いので確保しようとしたが，確保に失敗した．
@retval JBXL_NET_BUF_ERROR     メッセージバッファにデータは存在するはずだが，原因不明の理由により獲得に失敗した．
@retval JBXL_NET_RECV_TIMEOUT  タイムアウト．
*/
int  ssl_tcp_recv_mstream_Buffer(int sock, SSL* ssl, Buffer* mesg, mstream* sb, int tm)
{
    int    cc;
    unsigned char* pp;

    if (mesg==NULL || sb==NULL) return JBXL_ARGS_ERROR;
    *mesg = make_Buffer(LBUF);                  // mesg の元のバッファ部は解放しない（tcp_recv_mstream_Buffer() と同じ）
    if (mesg->buf==NULL) return JBXL_MALLOC_ERROR;

    if (sb->buf==NULL) {
        *sb = make_mstream(RECVBUFSZ);
        if (sb->buf==NULL) {
            free_Buffer(mesg);
            return JBXL_MALLOC_ERROR;
        }
    }

    while (sb->datano==0) {
        cc = ssl_tcp_recv_Buffer_wait(sock, ssl, mesg, tm);
        if (cc<=0) {
            free_Buffer(mesg);
            return cc;
        }
        put_mstream(sb, mesg->buf);
        clear_Buffer(mesg);
    }

    pp = get_mstream(sb);
    if (pp==NULL) {
        free_Buffer(mesg);
        return JBXL_NET_BUF_ERROR;
    }
    cc = copy_s2Buffer((char*)pp, mesg);
    free(pp);
    if (cc<0) {
        free_Buffer(mesg);
        return JBXL_MALLOC_ERROR;
    }

    return mesg->vldsz;
}


/**
int  ssl_tcp_recv_lines_Buffer(int sock, SSL* ssl, Buffer* mesg, int tm)

SSL or TCP経由でメッセージを受信する．複数行分（\nで終わることが保証される）のデータを
取り出さすことのできる簡易バッファ機能付き．ここからさらに一行分のデータを取り出すには，
get_line() などを使用する．@n
また，ネットワークより直接一行づつ取り出すには，tcp_recv_mstream_Buffer() を使うほうが良い．

@param  sock    ソケット記述子
@param  ssl     SSL用ストリーム
@param  *mesg   受信用データバッファ．予めメモリを確保しておく．
@param  tm      タイムアウト時間．秒単位．

@retval 1以上  受信されたバイト数．
@retval 0      おそらくは相手側がセッションをクローズした．
@retval JBXL_SSL_RECV_ERROR    受信エラー．
@retval JBXL_ARGS_ERROR        buf がNULL
@retval JBXL_NET_RECV_TIMEOUT  タイムアウト．

@bug 受信データが必ずLFで終わることが保障されている場合にしか使用できない．つまり汎用的には「使えない」
@see tcp_recv_mstream_Buffer()
*/
int  ssl_tcp_recv_lines_Buffer(int sock, SSL* ssl, Buffer* mesg, int tm)
{
    int    cc;
    Buffer buf;

    if (mesg==NULL || mesg->buf==NULL) return JBXL_ARGS_ERROR;
    buf = make_Buffer(LBUF);
    if (buf.buf==NULL) return JBXL_MALLOC_ERROR;

    cc = ssl_tcp_recv_Buffer_wait(sock, ssl, &buf, tm);
    while (cc>0) {
        if (cat_Buffer(&buf, mesg)<0) {
            cc = JBXL_MALLOC_ERROR;
            break;
        }
        if (buf.buf[cc-1]==CHAR_LF) break;
        clear_Buffer(&buf);
        cc = ssl_tcp_recv_Buffer_wait(sock, ssl, &buf, tm);
    }
    free_Buffer(&buf);
        
    if (cc<=0) {
        free_Buffer(mesg);
        return cc;
    }

    return mesg->vldsz;
}


#endif
