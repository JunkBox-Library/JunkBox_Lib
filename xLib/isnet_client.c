/**
@brief    ISNET プロトコルのクライアント側の処理 (コマンドの送信，応答の受信，認証，鍵交換，暗号化通信の開始と終了)
@file     isnet_client.c
*/

// このファイルは isnet.c の末尾から #include される（#ifdef ENABLE_SSL の中）．単独ではコンパイルしないこと．
// Buffer などの定義は isnet.c でインクルードしたヘッダのものを使う．

/////////////////////////////////////////////////////////////////////////////////////////////////////////
// クライアント側での受信処理（行単位）
//

/*
受信データは行単位で扱う．サーバは "OK" とそれに続くデータ（SPKI, SALT）を続けて送信するため，
1回の recv() に複数の行がまとめて届くことがある．そのため受信データは一旦メッセージストリームに
バッファリングし，そこから一行ずつ取り出す．

メッセージストリームはソケットに結び付けて保持する．接続を開始・終了する時には
reset_isnet_client_stream() を呼び出すこと．
*/

static int     ISNET_Client_Sock = -1;
static mstream ISNET_Client_Stream;             // static なので buf==NULL で初期化される


/**
void  reset_isnet_client_stream(void)

クライアント側の受信用メッセージストリームを破棄する．
接続の開始時と終了時に呼び出す．
*/
void  reset_isnet_client_stream(void)
{
    free_mstream(&ISNET_Client_Stream);
    ISNET_Client_Sock = -1;
}


/**
static int  isnet_recv_line(int sock, Buffer* line, int tm)

サーバから一行を受信する．改行コードは削除される．空行は読み飛ばす．

@param  sock    サーバのソケット．
@param[out] line  受信した行．要 free_Buffer()．エラーの場合は buf==NULL．
@param  tm      タイムアウト時間．秒単位．

@retval 1以上   受信した行のバイト数．
@retval 0       サーバがセッションをクローズした．
@retval 0未満   受信エラー（tcp_recv_mstream_Buffer() の戻り値）．
*/
static int  isnet_recv_line(int sock, Buffer* line, int tm)
{
    int cc;

    *line = init_Buffer();
    if (sock!=ISNET_Client_Sock) {              // 別のソケットのデータは捨てる
        free_mstream(&ISNET_Client_Stream);
        ISNET_Client_Sock = sock;
    }

    while (TRUE) {
        cc = tcp_recv_mstream_Buffer(sock, line, &ISNET_Client_Stream, tm);
        if (line->buf==NULL) {                  // 切断またはエラー
            if (cc>0) cc = JBXL_NET_RECV_ERROR;
            return cc;
        }
        if (cc<0) {
            free_Buffer(line);
            *line = init_Buffer();
            return cc;
        }
        if (line->vldsz>0) break;
        free_Buffer(line);                      // 空行（CR と LF が別々に届いた場合など）は読み飛ばす
    }

    return line->vldsz;
}


/**
static Buffer  isnet_plain_line(Buffer line, Buffer* key, EVP_CIPHER* cipher)

受信した一行を平文に戻す．暗号化通信でない場合は複製を返す．

@return 平文．要 free_Buffer()．復号に失敗した場合は buf==NULL．
*/
static Buffer  isnet_plain_line(Buffer line, Buffer* key, EVP_CIPHER* cipher)
{
    Buffer dec;

    if (key==NULL || cipher==NULL) return dup_Buffer(line);
    if (key->buf==NULL || key->vldsz<SSL_IV_SIZE) return init_Buffer();

    dec = get_plain_sBuffer(line, key, cipher);
    if (dec.buf!=NULL && dec.vldsz<=0) {
        free_Buffer(&dec);
        dec = init_Buffer();
    }
    return dec;
}



/////////////////////////////////////////////////////////////////////////////////////////////////////////
// クライアント側でのコマンド送信処理
//

/**
int  send_command_recv_ans(int sock, char* command, int tm, Buffer* key, EVP_CIPHER* cipher)

サーバにコマンド（@\r@\nを自動的に添付）を送り，"OK" か "ERR" の返答を待つ．

@param  sock     サーバのソケット．
@param  command  サーバへ送るコマンド．
@param  tm       タイムアウト時間．秒単位．
@param  key      暗号鍵
@param  cipher   暗号方式

@retval 0       正常終了  （サーバから "OK" を受信した）
@retval 1以上   エラー番号（サーバから "ERR"を受信した）．
@retval JBXL_NET_SEND_ERROR   送信エラー（暗号化に失敗した場合を含む）
@retval JBXL_NET_RECV_ERROR   受信エラー．サーバが切断した場合を含む．
@retval JBXL_ARGS_ERROR       コマンドが NULL．
@retval JBXL_ISNET_CMD_ERROR  サーバから "OK", "ERR" 以外のものを受信した．または復号に失敗した．
@retval その他の負数          受信エラー（タイムアウトなど）
*/
int  send_command_recv_ans(int sock, char* command, int tm, Buffer* key, EVP_CIPHER* cipher)
{
    int     cc, nn;
    Buffer  buf, line, dec, ans, eno;

    if (command==NULL) return JBXL_ARGS_ERROR;

    // 送信
    buf = make_Buffer_bystr(command);
    if (buf.buf==NULL) return JBXL_MALLOC_ERROR;
    cat_s2Buffer("\r\n", &buf);
    cc = tcp_send_crypt_sBuffer(sock, &buf, key, cipher);
    memset(buf.buf, 0, buf.bufsz);              // パスワードを含むことがあるので消去
    free_Buffer(&buf);
    if (cc<=0) {                                // 暗号化に失敗すると何も送信されず 0 が返る
        DEBUG_MODE PRINT_MESG("SEND_COMMAND_RECV_ANS: send error = %d\n", cc);
        return JBXL_NET_SEND_ERROR;
    }

    // 受信
    cc = isnet_recv_line(sock, &line, tm);
    if (cc<=0) {
        DEBUG_MODE PRINT_MESG("SEND_COMMAND_RECV_ANS: recv error = %d\n", cc);
        return (cc==0) ? JBXL_NET_RECV_ERROR : cc;
    }

    dec = isnet_plain_line(line, key, cipher);
    free_Buffer(&line);
    if (dec.buf==NULL) {
        DEBUG_MODE PRINT_MESG("SEND_COMMAND_RECV_ANS: decrypt error\n");
        return JBXL_ISNET_CMD_ERROR;
    }
    chomp_Buffer(&dec);

    ans = get_command(dec);
    if (ans.buf==NULL) {
        nn = JBXL_ISNET_CMD_ERROR;
    }
    else if (!strcmp("OK",  (const char*)ans.buf)) {
        nn = 0;
    }
    else if (!strcmp("ERR", (const char*)ans.buf)) {
        eno = get_operand(dec);
        nn  = (eno.buf!=NULL) ? atoi((const char*)eno.buf) : 0;
        if (nn<=0) nn = JBXL_ISNET_CMD_ERROR;   // エラー番号が読めない場合
        free_Buffer(&eno);
        DEBUG_MODE PRINT_MESG("SEND_COMMAND_RECV_ANS: error = %d\n", nn);
    }
    else {
        nn = JBXL_ISNET_CMD_ERROR;
    }

    free_Buffer(&dec);
    free_Buffer(&ans);

    return nn;
}


/**
Buffer  recv_mesg_until_end(int sock, int tm, Buffer* key, EVP_CIPHER* cipher)

非暗号化データの場合は "END" の行が送られて来るまで，メッセージを受信する．@n
暗号化データの場合は，一行（暗号化データ）を受信して復号する．

@param  sock    サーバのソケット．
@param  tm      タイムアウト時間．秒単位．
@param  key     暗号鍵
@param  cipher  暗号方式

@return 受信データ．各行は @\r@\n で区切られ，最後の "END@\r@\n" を含む．暗号の場合は復号化される．@n
        エラーの場合は buf==NULL で，state にエラー番号が入る．
*/
Buffer  recv_mesg_until_end(int sock, int tm, Buffer* key, EVP_CIPHER* cipher)
{
    int    cc;
    Buffer ret, line;

    ret = init_Buffer();

    // 暗号化データ: 一行で送られて来る
    if (key!=NULL && cipher!=NULL) {
        cc = isnet_recv_line(sock, &line, tm);
        if (cc<=0) {
            ret.state = (cc==0) ? JBXL_NET_RECV_ERROR : cc;
            return ret;
        }
        ret = isnet_plain_line(line, key, cipher);
        free_Buffer(&line);
        if (ret.buf==NULL) ret.state = JBXL_ISNET_CMD_ERROR;
        return ret;
    }

    // 非暗号化データ: "END" の行まで
    ret = make_Buffer(LBUF);
    if (ret.buf==NULL) {
        ret.state = JBXL_MALLOC_ERROR;
        return ret;
    }

    while (TRUE) {
        cc = isnet_recv_line(sock, &line, tm);
        if (cc<=0) {
            free_Buffer(&ret);
            ret = init_Buffer();
            ret.state = (cc==0) ? JBXL_NET_RECV_ERROR : cc;
            return ret;
        }
        cat_Buffer(&line, &ret);
        cat_s2Buffer("\r\n", &ret);
        if (!strcmp("END", (const char*)line.buf)) {
            free_Buffer(&line);
            break;
        }
        free_Buffer(&line);
    }

    return ret;
}


/**
Buffer  send_algor_recv_spki(int sock, char* algor, int tm, Buffer* key, EVP_CIPHER* cipher)

サーバへ公開鍵暗号アルゴリズム algorを使用することを通知し，サーバから SPKIをもらう．

@param  sock    サーバへのソケット
@param  algor   使用アルゴリズム．現在サポートしているのは "DH" のみ．
@param  tm      タイムアウト(sec)
@param  key     暗号鍵
@param  cipher  暗号方式

@return サーバの X.509 SPKI (DER)．エラーの場合は buf==NULL で，state にエラー番号が入る．
*/
Buffer  send_algor_recv_spki(int sock, char* algor, int tm, Buffer* key, EVP_CIPHER* cipher)
{
    int  cc;
    Buffer com, ret, buf;

    ret = init_Buffer();                                // 初期化
    if (algor==NULL) return ret;

    com = make_Buffer_bystr((char*)"KEYEX ");
    cat_s2Buffer(algor, &com);
    cc = send_command_recv_ans(sock, (char*)com.buf, tm, key, cipher);
    free_Buffer(&com);
    if (cc!=0) {
        ret.state = cc;
        return ret;
    }

    ret = recv_mesg_until_end(sock, tm, key, cipher);   // サーバの返答
    if (ret.buf==NULL) return ret;

    buf = get_line_Buffer(ret, 1);                      // SPKI(BASE64)
    free_Buffer(&ret);
    if (buf.buf==NULL) {
        ret = init_Buffer();
        ret.state = JBXL_ISNET_SPKI_ERROR;
        return ret;
    }

    ret = decode_base64_Buffer(buf);                    // 鍵をデコードする．
    free_Buffer(&buf);
    if (ret.buf==NULL || ret.vldsz<=0) {
        free_Buffer(&ret);
        ret = init_Buffer();
        ret.state = JBXL_ISNET_SPKI_ERROR;
    }

    return ret;
}


/**
int  send_spki_recv_ans(int sock, Buffer mkey, int tm, Buffer* key, EVP_CIPHER* cipher)

サーバへ自分の SPKI(DER)を送信して，返答を待つ．

@param  sock    サーバへのソケット
@param  mkey    自分の SPKI (DER)
@param  tm      タイムアウト(sec)
@param  key     暗号鍵
@param  cipher  暗号方式

@retval 0      正常終了
@retval 0以外  サーバからのエラー番号，またはエラー
*/
int  send_spki_recv_ans(int sock, Buffer mkey, int tm, Buffer* key, EVP_CIPHER* cipher)
{
    int  cc;
    Buffer enc;

    if (mkey.buf==NULL || mkey.vldsz<=0) return JBXL_ISNET_SPKI_ERROR;

    enc = encode_base64_Buffer(mkey);                   // 自分の公開鍵情報をエンコード
    if (enc.buf==NULL) return JBXL_ISNET_SPKI_ERROR;

    cc = send_command_recv_ans(sock, (char*)"KEYEX SPKI", tm, key, cipher);
    if (cc==0) {
        cc = send_command_recv_ans(sock, (char*)enc.buf, tm, key, cipher);
    }
    free_Buffer(&enc);

    return cc;
}



/////////////////////////////////////////////////////////////////////////////////////////////////////////
// クライアント側での認証処理
//

/**
int  check_auth(Buffer ahost, int aport, Buffer userid, Buffer passwd, int chmode, int keyex, int cryptm, char* cfn, int cont)

認証サーバに接続し，認証を行なう．

keyex, cryptm が両方指定してある場合には暗号化通信が行なわれる．
暗号化通信を行ない，かつ cfn がNULLで無い場合は，サーバの確認を行う．

@param  ahost   認証ホストの名前．
@param  aport   認証ホストのポート番号．
@param  userid  ユーザID
@param  passwd  パスワード
@param  chmode  チャレンジキー交換モード．OFF:チャレンジキーを交換しない．ON:チャレンジキーを交換する．
                暗号化通信が行われない場合は，強制的にチャレンジキーを交換する(ONになる)．
@param  keyex   鍵交換アルゴリズム
@param  cryptm  共有鍵暗号アルゴリズム
@param  cfn     認証ホストの公開鍵が保存されたファイル．認証ホスト検証用．NULLの場合は検証しない．
@param  cont    暗号合意，またはサーバ確認に失敗した場合に処理を継続するかどうか．
                TRUE:処理を続ける（暗号化せず，チャレンジキーを使用する）．FALSE:エラーを返す．

@retval 0      正常終了．
@retval JBXL_ISNET_PASSWD_ERROR     ユーザ認証失敗(ユーザは存在するが，パスワードが一致しない)
@retval JBXL_ISNET_USER_ERROR       ユーザ認証失敗(ユーザが存在しない)
@retval JBXL_ISNET_CONNECT_ERROR    認証サーバとの接続エラー
@retval JBXL_ISNET_START_ERROR      認証サーバとの通信開始エラー （相手は認証サーバでない？）
@retval JBXL_ISNET_CHALLENGE_ERROR  チャレンジキー合意エラー
@retval その他                      暗号合意エラー（start_CRYPT_transfer() の戻り値）

@attention
暗号合意に失敗して処理を続ける場合（cont==TRUE）は，パスワードを平文で送らないために
必ずチャレンジキーを使用する．サーバがチャレンジキーを受け付けない場合は認証は失敗する．
*/
int  check_auth(Buffer ahost, int aport, Buffer userid, Buffer passwd, int chmode, int keyex, int cryptm, char* cfn, int cont)
{
    int    cryptf = FALSE, sock, cc, ret = 0, tm = 10;
    char*  pass   = NULL;
    char*  chip   = NULL;
    Buffer ipaddr = init_Buffer();
    Buffer buf    = init_Buffer();
    Buffer salt   = init_Buffer();
    Buffer shdkey = init_Buffer();
    Buffer* key   = NULL;
    EVP_CIPHER* cipher = NULL;

    if (ahost.buf==NULL || userid.buf==NULL || passwd.buf==NULL) return JBXL_ARGS_ERROR;

    // 認証サーバへ接続
    sock = tcp_client_socket((char*)ahost.buf, aport);
    if (sock<0) {
        DEBUG_MODE PRINT_MESG("CHECK_AUTH: auth server open error.\n");
        return JBXL_ISNET_CONNECT_ERROR;
    }
    reset_isnet_client_stream();
    DEBUG_MODE PRINT_MESG("CHECK_AUTH: auth server opened.\n");

    // 通信開始
    cc = send_command_recv_ans(sock, (char*)"HELLO", tm, NULL, NULL);
    if (cc!=0) {
        ret = JBXL_ISNET_START_ERROR;
        goto END;
    }

    // 暗号合意
    if (keyex!=0 && cryptm!=0) {
        chip = get_ipaddr_byname((char*)ahost.buf, AF_INET);
        if (chip!=NULL) {
            ipaddr = make_Buffer_bystr(chip);
            freeNull(chip);
        }
        cc = start_CRYPT_transfer(sock, keyex, cryptm, ipaddr, cfn, tm, &shdkey, &cipher);
        free_Buffer(&ipaddr);

        if (cc==0) {
            cryptf = TRUE;                      // 以後暗号化通信
            key    = &shdkey;
        }
        else {
            DEBUG_MODE PRINT_MESG("CHECK_AUTH: crypt negotiation error = %d\n", cc);
            if (!cont) {
                ret = cc;
                goto END;
            }
            // 暗号化せずに続ける．start_CRYPT_transfer() が shdkey, cipher を解放済み．
        }
    }

    // チャレンジキー合意
    if (!cryptf) chmode = ON;                   // 暗号化しない場合は必ずチャレンジキーを使う

    if (chmode==ON) {
        cc = send_command_recv_ans(sock, (char*)"KEYEX CHLNG", tm, key, cipher);
        if (cc!=0) {
            ret = JBXL_ISNET_CHALLENGE_ERROR;
            goto END;
        }
    }
    else {
        cc = send_command_recv_ans(sock, (char*)"KEYEX NOCHLNG", tm, key, cipher);
        if (cc!=0) {
            if (cc==169) {                      // Unkown KEYEX operand. Support for old version.
                chmode = ON;
            }
            else {
                ret = JBXL_ISNET_CHALLENGE_ERROR;
                goto END;
            }
        }
    }

    /////////////////////////////////////////
    // ユーザIDを送る．
    buf = make_Buffer_bystr("USERID ");
    cat_Buffer(&userid, &buf);
    cc = send_command_recv_ans(sock, (char*)buf.buf, tm, key, cipher);
    free_Buffer(&buf);
    if (cc!=0) {
        ret = JBXL_ISNET_USER_ERROR;
        goto END;
    }

    // SALTを得る．
    if (chmode==ON) {
        salt = recv_mesg_until_end(sock, tm, key, cipher);
        if (salt.buf==NULL) {
            ret = JBXL_ISNET_CHALLENGE_ERROR;
            goto END;
        }
        //DEBUG_MODE PRINT_ESC("SALT = [%s]\n", (char*)salt.buf);
    }

    // パスワードを計算して送る．
    buf = make_Buffer_bystr("PASSWD ");
    if (chmode==ON) {
        pass = x2crypt((char*)passwd.buf, (char*)salt.buf);
        if (pass==NULL) {
            ret = JBXL_ISNET_CHALLENGE_ERROR;
            goto END;
        }
        cat_s2Buffer(pass, &buf);
        memset(pass, 0, strlen(pass));
        freeNull(pass);
    }
    else {
        cat_Buffer(&passwd, &buf);
    }
    cc = send_command_recv_ans(sock, (char*)buf.buf, tm, key, cipher);
    memset(buf.buf, 0, buf.bufsz);              // パスワードを消去
    free_Buffer(&buf);

    if (cc!=0) {
        ret = JBXL_ISNET_PASSWD_ERROR;
        goto END;
    }

    // 暗号化通信終了．サーバが CRYPT RESET を受け付けたら（OK），以後は平文で通信する．
    {
        Buffer*     bye_key    = key;               // cipher は後で解放するので，BYE 用に別の変数を使う
        EVP_CIPHER* bye_cipher = cipher;
        if (cryptf && stop_CRYPT_transfer(sock, tm, &shdkey, cipher)==0) {
            bye_key    = NULL;
            bye_cipher = NULL;
        }
        send_command_recv_ans(sock, (char*)"BYE", tm, bye_key, bye_cipher);
    }
    DEBUG_MODE PRINT_MESG("CHECK_AUTH: auth server normally closed.\n");

END:
    socket_close(sock);
    reset_isnet_client_stream();

    if (buf.buf!=NULL) {
        memset(buf.buf, 0, buf.bufsz);
        free_Buffer(&buf);
    }
    free_Buffer(&salt);
    free_EVP_CIPHER(&cipher);
    if (shdkey.buf!=NULL) {
        memset(shdkey.buf, 0, shdkey.bufsz);    // 共有鍵を消去
        free_Buffer(&shdkey);
    }

    return ret;
}



/////////////////////////////////////////////////////////////////////////////////////////////////////////
// クライアント側での暗号開始・終了処理
//

/**
int  start_CRYPT_transfer(int sock, int keyex, int cryptm, Buffer ipaddr, char* cfn, int tm, Buffer* shdkey, EVP_CIPHER** cipher)

サーバ側と暗号化通信を行うためのネゴシエーションを行う．

ネゴシエーションが成功した場合，この関数終了後から暗号化通信が始まる．

@param  sock    認証ホストへのソケット．
@param  keyex   鍵交換アルゴリズムを指定（現在の所，SSL_DH のみ）．
@param  cryptm  共通鍵暗号のアルゴリズム（SSL_AES128CBC または SSL_3DES3CBC）
@param  ipaddr  認証ホストのIPアドレス．認証ホスト検証用．
@param  cfn     認証ホストの公開鍵が保存されたファイル．認証ホスト検証用．NULLの場合は検証しない．
@param  tm      タイムアウト(sec)
@param[out]  shdkey  共通鍵が返る．失敗した場合は解放される．
@param[out]  cipher  暗号タイプが返る．失敗した場合は NULL．

@retval 0      成功．これ以後，暗号化による通信を行う．
@retval JBXL_ISNET_SERVER_ERROR     認証ホストの検証エラー
@retval JBXL_ISNET_PUBKEYALG_ERROR  知らない公開鍵暗号アルゴリズム
@retval JBXL_ISNET_CMNKEYALG_ERROR  知らない共通鍵暗号アルゴリズム
@retval JBXL_ISNET_NULLANS_ERROR    サーバからの返答が NULL
@retval JBXL_ISNET_DHKEY_ERROR      DH鍵または共有鍵の生成エラー
@retval その他                      サーバからのエラー番号，または通信エラー
*/
int  start_CRYPT_transfer(int sock, int keyex, int cryptm, Buffer ipaddr, char* cfn, int tm, Buffer* shdkey, EVP_CIPHER** cipher)
{
    int      cc;
    char*    crypt_cmd = NULL;
    Buffer   spki, mpki;
    JBXL_DH* dhkey = NULL;

    if (shdkey==NULL || cipher==NULL) return JBXL_ARGS_ERROR;
    *cipher = NULL;

    if (keyex!=SSL_DH) return JBXL_ISNET_PUBKEYALG_ERROR;
    if      (cryptm==SSL_AES128CBC) crypt_cmd = (char*)"CRYPT AES128CBC";
    else if (cryptm==SSL_3DES3CBC)  crypt_cmd = (char*)"CRYPT 3DES3CBC";
    else return JBXL_ISNET_CMNKEYALG_ERROR;

    // サーバの SPKI を受信
    spki = send_algor_recv_spki(sock, (char*)"DH", tm, NULL, NULL);
    if (spki.buf==NULL) {
        PRINT_MESG("ERROR: start_CRYPT_transfer: spki is NULL (%d)\n", spki.state);
        return JBXL_ISNET_NULLANS_ERROR;
    }
    DEBUG_MODE PRINT_MESG("START_CRYPT: server SPKI = %d bytes\n", spki.vldsz);

    // サーバの確認（SPKI の受信後に行う）
    if (cfn!=NULL && ipaddr.buf!=NULL) {
        if (!check_server_spki(ipaddr, spki, cfn)) {
            free_Buffer(&spki);
            return JBXL_ISNET_SERVER_ERROR;
        }
    }

    // 自分の DH鍵と SPKI
    mpki = gen_DHspki_fs(spki, &dhkey);
    if (dhkey==NULL || mpki.buf==NULL || mpki.vldsz<=0) {
        PRINT_MESG("ERROR: start_CRYPT_transfer: cannot generate DH key\n");
        ERR_print_errors_fp(stderr);
        if (dhkey!=NULL) JBXL_DH_free(dhkey);
        free_Buffer(&spki);
        free_Buffer(&mpki);
        return JBXL_ISNET_DHKEY_ERROR;
    }

    // 共有鍵
    cc = gen_CRYPT_SharedKey(keyex, spki, shdkey, (void*)dhkey);
#ifdef ISNET_LEGACY_KEY
    // 2025年8月以前の JunkBox_Lib）との互換用．
    // 【安全でない】共有鍵を全ゼロに置き換え，MAC の無い旧形式で暗号化する（ssl_tool.h で SSL_LEGACY_EVP_FORMAT になる）．
    // 旧版との相互運用に限り使い，通常のビルドや認証情報を保護する構成では定義しないこと．
    // 旧版の gen_CRYPT_SharedKey() は共有鍵を計算できなくても TRUE を返していたので，cc によらず 0 の鍵にする．
    {
        int sz = JBXL_DH_size(dhkey);
        if (shdkey->buf!=NULL) memset(shdkey->buf, 0, shdkey->bufsz);
        free_Buffer(shdkey);
        *shdkey = make_Buffer(sz);              // 0 で初期化
        shdkey->vldsz = sz;
        cc = (shdkey->buf!=NULL);
    }
#endif
    JBXL_DH_free(dhkey);
    free_Buffer(&spki);

    if (!cc || shdkey->buf==NULL || shdkey->vldsz<SSL_IV_SIZE) {
        PRINT_MESG("ERROR: start_CRYPT_transfer: cannot generate shared key\n");
        ERR_print_errors_fp(stderr);
        free_Buffer(&mpki);
        free_Buffer(shdkey);
        return JBXL_ISNET_DHKEY_ERROR;
    }
    DEBUG_MODE PRINT_MESG("START_CRYPT: shared key = %d bytes\n", shdkey->vldsz);

    // 自分の SPKI を送信し，暗号方式を指定する
    cc = send_spki_recv_ans(sock, mpki, tm, NULL, NULL);
    free_Buffer(&mpki);
    if (cc==0) {
        cc = send_command_recv_ans(sock, crypt_cmd, tm, NULL, NULL);
    }
    if (cc==0) {
        *cipher = init_EVPAPI_Buffer(cryptm);
        if (*cipher==NULL) cc = JBXL_ISNET_CMNKEYALG_ERROR;
    }

    if (cc!=0) {
        DEBUG_MODE PRINT_MESG("START_CRYPT: negotiation error = %d\n", cc);
        memset(shdkey->buf, 0, shdkey->bufsz);
        free_Buffer(shdkey);
        *cipher = NULL;
        return cc;
    }

    return 0;
}


/**
int  stop_CRYPT_transfer(int sock, int tm, Buffer* shdkey, EVP_CIPHER* cipher)

クライアント側での暗号化通信終了処理．

サーバに暗号使用終了を伝える．

サーバは CRYPT RESET に暗号化したまま OK を返し，その後は平文で通信する．
この関数が 0 を返した場合は，以後 key, cipher に NULL を指定して（平文で）通信すること．
0 以外の場合は，サーバは暗号化を続けているので，同じ shdkey, cipher で通信する．
（以前の版のサーバは CRYPT RESET を受けても暗号化を止めなかった）

@param  sock    サーバへのソケット
@param  tm      タイムアウト時間(sec)
@param  shdkey  共通鍵
@param  cipher  暗号タイプ

@retval 0     正常終了  （サーバから"OK"を受信した）
@retval 1以上 エラー番号（サーバから"ERR"を受信した）．
@retval 負数  エラー
*/
int  stop_CRYPT_transfer(int sock, int tm, Buffer* shdkey, EVP_CIPHER* cipher)
{
    int cc;

    cc = send_command_recv_ans(sock, (char*)"CRYPT RESET", tm, shdkey, cipher);
    return cc;
}

