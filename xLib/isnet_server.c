/**
@brief    ISNET プロトコルのサーバ側のコマンドの処理 (接続の確認，利用者 ID，パスワードの照合，鍵交換，暗号方式の設定)
@file     isnet_server.c
*/

// このファイルは isnet.c の末尾から #include される（#ifdef ENABLE_SSL の中）．単独ではコンパイルしないこと．
// Buffer などの定義は isnet.c でインクルードしたヘッダのものを使う．

Buffer* Base64_DHspki   = NULL;
Buffer* Base64_RSAspki  = NULL;

Buffer* CRYPT_SharedKey = NULL;
EVP_CIPHER* CRYPT_Type  = NULL;
JBXL_DH* DHkey          = NULL;

Buffer* User_ID         = NULL;
Buffer* User_Passwd     = NULL;
Buffer* User_Salt       = NULL;

int  No_isNet_Chlng     = FALSE;    // チャレンジキーを使用する (サーバ側の状態を表す)
int  Use_isNet_Ldap     = FALSE;
int  Use_isNet_Crypt    = FALSE;


#define  ISNET_SPKI_RECV_MAX    8192        ///< KEYEX SPKI で受信する 1行の長さの上限（バイト）．行末の LF（CR LF）を含む
#define  ISNET_SPKI_RECV_TIME   20          ///< KEYEX SPKI の受信の開始から完了までの制限時間（秒）


#ifdef ENABLE_LDAP
JBXL_LDAP_Host* LdapHost = NULL;
JBXL_LDAP_Dn*   LdapBind = NULL;
#endif


/////////////////////////////////////////////////////////////////////////////////////////////////////////
// サーバ側でのコマンド受信処理
//

/**
int  command_USERID(Buffer operand, Buffer comment, int sock)

USERIDコマンドを処理する．サーバ側処理．

チャレンジコードを要求しない場合，パスワードが生で流れる可能性があるので，必ず暗号化すること．

@param  operand  コマンドのオペランド
@param  comment  コマンドのコメント
@param  sock     クライアントへのソケット

@retval 0        成功
@retval 0以外    エラー番号

@par エラー番号
120 - 129．メモリ不足の場合も 129 を返す．
*/
int  command_USERID(Buffer operand, Buffer comment, int sock)
{
    char* pass  = NULL;
    char* salt0 = NULL;
    char* salt1 = NULL;
    char* salt2 = NULL;
    Buffer  buf = init_Buffer();
    int   err = FALSE;

    UNUSED(comment);

    if (operand.buf!=NULL) pass = get_passwd((char*)operand.buf);
    if (pass==NULL) {
        tcp_send_crypt_mesg(sock, (char*)"ERR 121 passwd get error.\r\n", CRYPT_SharedKey, CRYPT_Type);
        DEBUG_MODE PRINT_MESG("ERR 121 passwd get error.\n");
        return 121;
    }

    if (No_isNet_Chlng==TRUE && Use_isNet_Crypt==FALSE) {
        freeNull(pass);
        tcp_send_crypt_mesg(sock, (char*)"ERR 122 both No Challenge Key mode and No Crypt mode are not used.\r\n", CRYPT_SharedKey, CRYPT_Type);
        DEBUG_MODE PRINT_MESG("ERR 122 both No Challenge Key mode and No Crypt mode are not used.\n");
        return 122;
    }

    if (No_isNet_Chlng==FALSE && Use_isNet_Ldap==TRUE) {
        freeNull(pass);
        tcp_send_crypt_mesg(sock, (char*)"ERR 123 both Challenge Key mode and Ldap mode are not used.\r\n", CRYPT_SharedKey, CRYPT_Type);
        DEBUG_MODE PRINT_MESG("ERR 123 both Challenge Key mode and Ldap mode are not used.\n");
        return 123;
    }

    if (User_ID!=NULL)     del_Buffer(&User_ID);
    if (User_Passwd!=NULL) del_Buffer(&User_Passwd);
    if (User_Salt!=NULL)   del_Buffer(&User_Salt);
    User_ID      = new_Buffer(0);
    User_Passwd  = new_Buffer(0);
    User_Salt    = new_Buffer(0);
    if (User_ID!=NULL)     *User_ID     = dup_Buffer(operand);
    if (User_Passwd!=NULL) *User_Passwd = make_Buffer_bystr(pass);
    if (User_ID==NULL || User_Passwd==NULL || User_Salt==NULL || User_ID->buf==NULL || User_Passwd->buf==NULL) {
        del_Buffer(&User_ID);               // メモリ不足
        del_Buffer(&User_Passwd);
        del_Buffer(&User_Salt);
        freeNull(pass);
        tcp_send_crypt_mesg(sock, (char*)"ERR 129 USERID error.\r\n", CRYPT_SharedKey, CRYPT_Type);
        DEBUG_MODE PRINT_MESG("ERR 129 USERID error.\n");
        return 129;
    }

    // パスワードが無い（*, !! など）
    // LDAP を使う場合（パスワードが "*"）の確認は PASSWD コマンドで行う．
    // 以前はここでパスワード無しで LDAP に問い合わせ，JBXL_LDAP_PASSWD_ERROR を「ユーザが存在する」として扱っていたが，
    // check_ldap_passwd() は空のパスワードを検索の前に JBXL_LDAP_PASSWD_ERROR にするので，ユーザの有無は分からなかった．
    if (strlen(pass)<=2) {
        freeNull(pass);
        tcp_send_crypt_mesg(sock, (char*)"OK\r\n", CRYPT_SharedKey, CRYPT_Type);
        return 0;
    }

    // Salt の生成
    if (pass[0]=='$') {
        int lsalt = 0;
        if      (pass[1]=='1') lsalt = LEN_DOLLAR_SALT;
        //else if (pass[1]=='2') lsalt = LEN_DOLLAR2_SALT;
        else if (pass[1]=='5') lsalt = LEN_DOLLAR5_SALT;
        else if (pass[1]=='6') lsalt = LEN_DOLLAR6_SALT;

        if (lsalt!=0) {
            *User_Salt = make_Buffer(lsalt*2 + 5);    // \r\n \r\n \0 で +5文字
            salt0 = cut_str(pass, 0, 2);
            salt1 = cut_str(pass, 0, lsalt-1);
            salt2 = randstr(lsalt-4);
            if (strlen(pass)<(size_t)lsalt || User_Salt->buf==NULL || salt0==NULL || salt1==NULL || salt2==NULL ||
                copy_s2Buffer(salt1, User_Salt)<0 || cat_s2Buffer("\r\n", User_Salt)<0 ||
                cat_s2Buffer(salt0,  User_Salt)<0 || cat_s2Buffer(salt2, User_Salt)<0 ||
                cat_s2Buffer("$",    User_Salt)<0) err = TRUE;
        }
    }
    //
    else if (strlen((const char*)pass)==LEN_DESPASS) {
        *User_Salt = make_Buffer(LEN_DESSALT*2 + 5);
        salt1 = cut_str(pass, 0, LEN_DESSALT-1);
        salt2 = randstr(LEN_DESSALT);
        if (User_Salt->buf==NULL || salt1==NULL || salt2==NULL ||
            copy_s2Buffer(salt1,  User_Salt)<0 || cat_s2Buffer("\r\n", User_Salt)<0 ||
            cat_s2Buffer (salt2,  User_Salt)<0) err = TRUE;
    }

    freeNull(pass);
    freeNull(salt0);
    freeNull(salt1);
    freeNull(salt2);
    if (err) free_Buffer(User_Salt);

    // 返信するチャレンジキーを先に作る（OK を返した後で失敗しないように）
    if (User_Salt->buf!=NULL && No_isNet_Chlng==FALSE) {
        buf = make_Buffer(LBUF);
        if (buf.buf==NULL || copy_Buffer(User_Salt, &buf)<0 || cat_s2Buffer("\r\nEND\r\n", &buf)<0) {
            free_Buffer(&buf);
            free_Buffer(User_Salt);
        }
    }

    if (User_Salt->buf!=NULL) {
        tcp_send_crypt_mesg(sock, (char*)"OK\r\n", CRYPT_SharedKey, CRYPT_Type);
        if (buf.buf!=NULL) {
            tcp_send_crypt_sBuffer(sock, &buf, CRYPT_SharedKey, CRYPT_Type);
            free_Buffer(&buf);
        }
    }
    else {
        tcp_send_crypt_mesg(sock, (char*)"ERR 129 USERID error.\r\n", CRYPT_SharedKey, CRYPT_Type);
        DEBUG_MODE PRINT_MESG("ERR 129 USERID error.\n");
        return 129;
    }

    return 0;
}


/**
int  command_PASSWD(Buffer operand, Buffer comment, int sock)

PASSWDコマンドを処理する．サーバ側処理．

@param  operand  コマンドのオペランド
@param  comment  コマンドのコメント
@param  sock     クライアントへのソケット

@retval 0        成功
@retval 0以外    エラー番号

@par エラー番号
130 - 139．USERID コマンドが成功していない場合は 131 を返す．
*/
int  command_PASSWD(Buffer operand, Buffer comment, int sock)
{
    char* opass = NULL;        // Password that from system
    char* npass = NULL;        // Password that crypted opass 
    char* salt  = NULL;

    UNUSED(comment);

    if (User_Passwd==NULL || User_Passwd->buf==NULL) {
        tcp_send_crypt_mesg(sock, (char*)"ERR 131 system has not a your password.\r\n", CRYPT_SharedKey, CRYPT_Type);
        DEBUG_MODE PRINT_MESG("ERR 131 system has not a your password.\n");
        return 131;
    }

#ifdef ENABLE_LDAP
    int  cc;
    if (!strcmp((const char*)User_Passwd->buf, "*") && Use_isNet_Ldap) {
        LDAP* ld = NULL;
        cc = JBXL_LDAP_PASSWD_ERROR;
        LdapHost = new_LDAP_Host();
        LdapBind = new_LDAP_Dn();
        if (LdapHost!=NULL && LdapBind!=NULL && User_ID!=NULL && User_ID->buf!=NULL && operand.buf!=NULL) {
            read_ldap_config(NULL, LdapHost, LdapBind);
            ld = open_ldap_connection(LdapHost, LdapBind);
        }
        if (ld!=NULL) {
            cc = simple_check_ldap_passwd(ld, (char*)User_ID->buf, (char*)operand.buf, LdapBind);
            close_ldap_connection(ld, &LdapHost, &LdapBind);
        }
        else {
            del_LDAP_Host(&LdapHost);
            del_LDAP_Dn(&LdapBind);
        }

        if (cc==0) {
            cc = tcp_send_crypt_mesg(sock, (char*)"OK\r\n", CRYPT_SharedKey, CRYPT_Type);
            return 0;
        }
        else {
            cc = tcp_send_crypt_mesg(sock, (char*)"ERR 138 PASSWD error.\r\n", CRYPT_SharedKey, CRYPT_Type);
            DEBUG_MODE PRINT_MESG("ERR 138 PASSWD error.\n");
            return 138;
        }
    }
#endif

    int lsalt = 0;
    size_t plen = strlen((const char*)User_Passwd->buf);
    if (User_Passwd->buf[0]=='$') {
        if      (User_Passwd->buf[1]=='1') lsalt = LEN_DOLLAR_SALT;
        //else if (User_Passwd->buf[1]=='2') lsalt = LEN_DOLLAR2_SALT;
        else if (User_Passwd->buf[1]=='5') lsalt = LEN_DOLLAR5_SALT;
        else if (User_Passwd->buf[1]=='6') lsalt = LEN_DOLLAR6_SALT;

        if (plen>=(size_t)lsalt) opass = (char*)&(User_Passwd->buf[lsalt]);
    }
    else if (plen==LEN_DESPASS) {
        lsalt = 2;
        opass = (char*)&(User_Passwd->buf[lsalt]);
    }

    char* salts = (User_Salt!=NULL) ? (char*)User_Salt->buf : NULL;

    //
    if (No_isNet_Chlng==FALSE) {    // Use Challenge Keys
        salt = get_line(salts, 2);
        if (salt!=NULL && opass!=NULL) {
            npass = (char*)crypt((const char*)opass, (const char*)salt);
            if (npass!=NULL && strlen(npass)>=(size_t)lsalt) npass = &(npass[lsalt]);
            else npass = NULL;
        }
        freeNull(salt);
        if (npass!=NULL && operand.buf!=NULL) {
            if (!strcmp((const char*)operand.buf, (const char*)npass)) {
                tcp_send_crypt_mesg(sock, (char*)"OK\r\n", CRYPT_SharedKey, CRYPT_Type);
                return 0;
            }
        }
    }
    else {    // Not Use Challenge Keys
        salt = get_line(salts, 1);
        if (salt!=NULL && operand.buf!=NULL) {
            npass = (char*)crypt((const char*)operand.buf, (const char*)salt);
            if (npass!=NULL && strlen(npass)>=(size_t)lsalt) npass = &(npass[lsalt]);
            else npass = NULL;
        }
        freeNull(salt);
        if (npass!=NULL && opass!=NULL) {
            if (!strcmp((const char*)opass, (const char*)npass)) {
                tcp_send_crypt_mesg(sock, (char*)"OK\r\n", CRYPT_SharedKey, CRYPT_Type);
                return 0;
            }
        }
    }

    tcp_send_crypt_mesg(sock, (char*)"ERR 139 PASSWD error.\r\n", CRYPT_SharedKey, CRYPT_Type);
    DEBUG_MODE PRINT_MESG("ERR 139 PASSWD error.\n");
    return 139;
}


/**
int  command_HELLO(Buffer operand, Buffer comment, int sock)

HELLOコマンドを処理する．サーバ側処理．OK を返答する．

@param  operand  コマンドのオペランド
@param  comment  コマンドのコメント
@param  sock     クライアントへのソケット

@retval 1以上    成功．OK の送信バイト数（tcp_send_crypt_mesg() の戻り値）
@retval 0以下    OK を送れなかった（tcp_send_crypt_mesg() の戻り値）

（以前の説明は「0 で成功，0 以外はエラー番号 100-109」だったが，実際の戻り値は上のとおり．動作は変えていない）
*/
int  command_HELLO(Buffer operand, Buffer comment, int sock)
{
    int  cc;

    UNUSED(operand);
    UNUSED(comment);
    //
    cc = tcp_send_crypt_mesg(sock, (char*)"OK\r\n", CRYPT_SharedKey, CRYPT_Type);
    return cc;
}


/**
int  command_BYE(Buffer operand, Buffer comment, int sock)

BYEコマンドを処理する．サーバ側処理．OK を返答する．

@param  operand  コマンドのオペランド
@param  comment  コマンドのコメント
@param  sock     クライアントへのソケット

@retval 1以上    成功．OK の送信バイト数（tcp_send_crypt_mesg() の戻り値）
@retval 0以下    OK を送れなかった（tcp_send_crypt_mesg() の戻り値）

（以前の説明は「0 で成功，0 以外はエラー番号 110-119」だったが，実際の戻り値は上のとおり．動作は変えていない）
*/
int  command_BYE(Buffer operand, Buffer comment, int sock)
{
    int  cc;

    UNUSED(operand);
    UNUSED(comment);
    //
    cc = tcp_send_crypt_mesg(sock, (char*)"OK\r\n", CRYPT_SharedKey, CRYPT_Type);
    //clear_CRYPT_parameter();
    return cc;
}


/**
static long long  _isnet_msec(void)

単調時計の現在値（ミリ秒）．時刻の変更の影響を受けない．取得できない場合は -1 を返す．
*/
static long long  _isnet_msec(void)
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
static int  _isnet_wait_recv(int sock, int msec)

最大 msec ミリ秒，受信できるようになるまで待つ．

@retval 1  受信できる（切断とエラーを含む．recv() で分かる）
@retval 0  時間切れ，またはシグナルによる中断．呼び出し側で残り時間を計算し直すこと
@retval JBXL_NET_RECV_ERROR  エラー（無効なソケットを含む）
*/
static int  _isnet_wait_recv(int sock, int msec)
{
    struct pollfd fds[1];

    memset(fds, 0, sizeof(fds));
    fds[0].events = POLLIN;
#ifdef WIN32
    fds[0].fd = (SOCKET)sock;
    int nd = WSAPoll(fds, 1, msec);
#else
    fds[0].fd = sock;
    int nd = poll(fds, 1, msec);
    if (nd<0 && errno==EINTR) return 0;
#endif
    if (nd==0) return 0;
    if (nd<0 || !(fds[0].revents & (POLLIN | POLLHUP | POLLERR))) return JBXL_NET_RECV_ERROR;
    return 1;
}


/**
static int  _isnet_recv_spki_line(int sock, Buffer* line)

KEYEX SPKI で，クライアントの SPKI の 1行（LF まで）を受信する．認証の前に使うので，受信する長さと時間を制限する．
sock から同時に読み込む処理が他に無いこと（受信できると分かってから読むまでの間に，データが減らないこと）．

領域は最初に ISNET_SPKI_RECV_MAX バイトだけ確保し，その後は増やさない．制限時間は受信の開始から完了までの全体に適用し，
少しずつ受信しても延長しない．
待機の後と受信の後にも時計を確認し，期限（ちょうどの場合を含む）に達していれば，LF を受信していても失敗とする．LF より後ろのデータは，ソケットに残す（読み捨てない）．

@param      sock  クライアントへのソケット
@param[out] line  受信した 1行（行末の LF，CR LF を含む）．要 free_Buffer()．失敗した場合は buf==NULL

@retval 1以上  受信した長さ
@retval 0      LF を受信する前に，相手が接続を閉じた
@retval JBXL_NET_RECV_ERROR    受信エラー
@retval JBXL_NET_RECV_TIMEOUT  ISNET_SPKI_RECV_TIME 秒以内に LF を受信できなかった
@retval JBXL_NET_BUFSZ_ERROR   LF を含む長さが ISNET_SPKI_RECV_MAX バイトを超えた
@retval JBXL_MALLOC_ERROR      メモリの確保に失敗した
*/
static int  _isnet_recv_spki_line(int sock, Buffer* line)
{
    int  ret  = JBXL_NET_BUFSZ_ERROR;
    int  size = 0;
#ifdef WIN32
    const int nowait = 0;
#else
    const int nowait = MSG_DONTWAIT;    // poll() の後にデータが破棄されていても，recv() で待ち続けない
#endif

    *line = make_Buffer(ISNET_SPKI_RECV_MAX);           // 実際には終端の \0 のために 1バイト多く確保される
    if (line->buf==NULL) return JBXL_MALLOC_ERROR;

    long long now = _isnet_msec();
    const long long deadline = now + ISNET_SPKI_RECV_TIME*1000LL;

    while (size<ISNET_SPKI_RECV_MAX) {
        if (now<0) {
            ret = JBXL_NET_RECV_ERROR;
            break;
        }
        if (now>=deadline) {
            ret = JBXL_NET_RECV_TIMEOUT;
            break;
        }
        int cc = _isnet_wait_recv(sock, (int)(deadline - now));
        now = _isnet_msec();
        if (cc==0) continue;                            // 期限の判定に戻る
        if (cc<0) {
            ret = cc;
            break;
        }
        if (now<0 || now>=deadline) continue;           // 待機から戻るのが遅れた．受信には進まない

        // 残りの大きさまでを取り出さずに調べ，LF があればその位置までだけを取り出す
        char* ptr = (char*)line->buf + size;
        cc = (int)recv(sock, ptr, ISNET_SPKI_RECV_MAX - size, MSG_PEEK | nowait);
        now = _isnet_msec();
        if (cc>0) {
            if (now<0 || now>=deadline) continue;
            char* lf = (char*)memchr(ptr, CHAR_LF, (size_t)cc);
            if (lf!=NULL) cc = (int)(lf - ptr) + 1;
            cc = (int)recv(sock, ptr, cc, nowait);
            now = _isnet_msec();
        }
        if (cc<=0) {
#ifndef WIN32
            if (cc<0 && (errno==EINTR || errno==EAGAIN || errno==EWOULDBLOCK)) continue;
#endif
            ret = (cc==0) ? 0 : JBXL_NET_RECV_ERROR;
            break;
        }
        if (now<0 || now>=deadline) continue;           // 受信が終わった時点で期限に達していれば，成功にしない

        size += cc;
        if (line->buf[size-1]==CHAR_LF) {
            line->buf[size] = '\0';
            line->vldsz = size;
            return size;
        }
    }

    free_Buffer(line);
    return ret;
}


/**
int  command_KEYEX(Buffer operand, Buffer comment, int sock)

KEYEXコマンドを処理する．サーバ側処理．

パスワード（及びその他の情報）の交換方法を指定する．
オペランドに公開鍵暗号のアルゴリズムが指定されたときに転送するサーバ側の SPKI は外部で
計算済みでなければならない（主にコマンド起動時）．

鍵交換アルゴリズムの指定の後，KEYEX SKPI が正常に処理されると，この関数は共有鍵を生成する．
生成された共有鍵は デフォルト共有鍵となる．

@param  operand  @b DH:      パスワード情報を暗号化するための，暗号化鍵の交換アルゴリズムとして 
                             Diffie-Hellman を指定する．サーバは続いて，自己のSPKIとして Diffie-Hellnan 
                             の SPKI(Base64_DHspki) をクラインとに転送する．
@n               @b RSA:     鍵交換アルゴリズムに RSA を設定し，サーバはSPKIとして RSAの SPKI(Base64_RSAspki)
                             をクライアントに転送する．未実装なので，常にエラー 162 を返す．
@n               @b SPKI:    クライアントは，続いて自己のSPKIをサーバへ転送する．サーバはそれを受け取り，
                             直前に指定された鍵交換のアルゴリズムに従って，共有鍵を生成する．
@n               @b CHLNG:   パスワードの交換にチャレンジキーを使用する．デフォルト．
@n               @b NOCHLNG: パスワードの交換にチャレンジキーを使用しない．この場合は必ず鍵交換
                             アルゴリズムを指定して暗号化鍵を交換し，通信を暗号化しなければならない．
@param  comment  コマンドのコメント
@param  sock     クライアントへのソケット

@retval 0        成功
@retval 正の値   エラー番号（ERR の返答を試みる．ERR の送信に失敗してもエラー番号を返す）
@retval JBXL_NET_SEND_ERROR  SPKI の OK を送れなかった（負の値．共有鍵は切り替えていない）．
                             クライアントと状態が食い違っている可能性があるので，呼び出し側は接続を終了すること．
@retval その他の負の値       クライアントの SPKI を受信できなかった．JBXL_NET_RECV_ERROR（受信エラー，切断），JBXL_NET_RECV_TIMEOUT
                             （時間切れ），JBXL_NET_BUFSZ_ERROR（長すぎる），JBXL_MALLOC_ERROR．呼び出し側は接続を終了すること．

@par エラー番号
160 - 169

@par SPKI の受信の制限
認証の前なので，受信する SPKI の 1行は LF（CR LF）を含めて 8192バイトまで，受信の開始から完了までの全体を 20秒までに制限する．
受信できなかった場合は返答を送らず，ソケットの送受信を shutdown() で止めてから負の値を返す（ソケットは閉じない．共有鍵は変えない）．

共有鍵を生成できなかった場合（163）は，それまでの共有鍵をそのまま使う（暗号化の状態は変わらない）．@n
SPKI の OK は元の共有鍵で暗号化して返し，最後まで送れた場合だけ新しい共有鍵に切り替える．
送れなかった場合は JBXL_NET_SEND_ERROR（負の値）を返し（返答は送らない），共有鍵は変えない．

@see get_CRYPT_SharedKey(), exchange_CRYPT_SharedKey() 
*/
int  command_KEYEX(Buffer operand, Buffer comment, int sock)
{
    static int keyex;
    Buffer buf;

    UNUSED(comment);

    if (operand.buf==NULL) {
        tcp_send_crypt_mesg(sock, (char*)"ERR 169 Unkown KEYEX operand.\n\r", CRYPT_SharedKey, CRYPT_Type);
        DEBUG_MODE PRINT_MESG("ERR 169 Unkown KEYEX operand.\r");
        return 169;
    }

    //
    if (!strcmp("DH", (const char*)operand.buf)) {
        buf = init_Buffer();
        if (Base64_DHspki!=NULL) {
            buf = make_Buffer(LBUF);
            if (buf.buf!=NULL && (copy_Buffer(Base64_DHspki, &buf)<0 || cat_s2Buffer("\r\nEND\r\n", &buf)<0)) {
                free_Buffer(&buf);
            }
        }
        if (buf.buf!=NULL) {
            Use_isNet_Crypt = TRUE;
            keyex = SSL_DH;
            tcp_send_crypt_mesg(sock, (char*)"OK\r\n", CRYPT_SharedKey, CRYPT_Type);
            tcp_send_crypt_sBuffer(sock, &buf, CRYPT_SharedKey, CRYPT_Type);
            free_Buffer(&buf);
        }
        else {
            tcp_send_crypt_mesg(sock, (char*)"ERR 161 KEYEX DH Error.\r\n", CRYPT_SharedKey, CRYPT_Type);
            DEBUG_MODE PRINT_MESG("ERR 161 KEYEX DH Error.\n");
            return 161;
        }
    }

    //
    else if (!strcmp("RSA", (const char*)operand.buf)) {
        // RSA による鍵交換は未実装（gen_CRYPT_SharedKey() は SSL_RSA で FALSE を返す）．
        // 以前は Base64_RSAspki を送って受け付けていたが，共有鍵が相手の SPKI そのもの（公開情報）になっていた．
        tcp_send_crypt_mesg(sock, (char*)"ERR 162 KEYEX RSA Error.\r\n", CRYPT_SharedKey, CRYPT_Type);
        DEBUG_MODE PRINT_MESG("ERR 162 KEYEX RSA Error.\n");
        return 162;
    }

    //
    else if (!strcmp("SPKI", (const char*)operand.buf)) {
        Buffer dkey;

        tcp_send_crypt_mesg(sock, (char*)"OK\r\n", CRYPT_SharedKey, CRYPT_Type);
        // SPKI は1行（LF まで）．認証の前なので，長さと全体の時間を制限して受信する
        int cc = _isnet_recv_spki_line(sock, &buf);
        if (cc<=0) {
            DEBUG_MODE PRINT_MESG("KEYEX: cannot receive SPKI (%d).\n", cc);
            shutdown(sock, 2);                          // 送受信を止める（SHUT_RDWR，SD_BOTH）．以後の受信は切断になる
            return cc==0 ? JBXL_NET_RECV_ERROR : cc;    // 接続を終了すべきエラー（エラー番号とは区別する）
        }
        dkey = get_plain_sBuffer(buf, CRYPT_SharedKey, CRYPT_Type);
        free_Buffer(&buf);
        chomp_Buffer(&dkey);
        buf = decode_base64_Buffer(dkey);
        free_Buffer(&dkey);

        // 新しい共有鍵は，生成に成功してから置き換える．失敗した場合は元の鍵（暗号化の状態）を変えない．
        // 返答（OK）は元の鍵で暗号化し，最後まで送れた場合だけ新しい鍵に切り替える（CRYPT コマンドと同じ規則）．
        // 以前は新しい鍵で返答していたので，暗号化中に鍵交換をやり直すとクライアントは返答を復号できなかった．
        Buffer* newkey = new_Buffer(0);
        if (newkey!=NULL && buf.buf!=NULL && gen_CRYPT_SharedKey(keyex, buf, newkey, (void*)DHkey)) {
            free_Buffer(&buf);
            if (tcp_send_crypt_mesg(sock, (char*)"OK\r\n", CRYPT_SharedKey, CRYPT_Type)<=0) {
                if (newkey->buf!=NULL) memset(newkey->buf, 0, newkey->bufsz);
                del_Buffer(&newkey);
                DEBUG_MODE PRINT_MESG("KEYEX: cannot send the answer.\n");
                return JBXL_NET_SEND_ERROR;         // 接続を終了すべきエラー（エラー番号とは区別する）
            }
            if (CRYPT_SharedKey!=NULL && CRYPT_SharedKey->buf!=NULL) memset(CRYPT_SharedKey->buf, 0, CRYPT_SharedKey->bufsz);
            del_Buffer(&CRYPT_SharedKey);
            CRYPT_SharedKey = newkey;
        }
        else {
            free_Buffer(&buf);
            del_Buffer(&newkey);
            tcp_send_crypt_mesg(sock, (char*)"ERR 163 cannot generate Shared KEY.\r\n", CRYPT_SharedKey, CRYPT_Type);
            DEBUG_MODE PRINT_MESG("ERR 163 cannot generate Shared KEY.\n");
            return 163;
        }
    }

    //
    else if (!strcmp("CHLNG", (const char*)operand.buf)) {
        if (!Use_isNet_Ldap) {
            No_isNet_Chlng = FALSE;
            tcp_send_crypt_mesg(sock, (char*)"OK\r\n", CRYPT_SharedKey, CRYPT_Type);
        }
        else {
            tcp_send_crypt_mesg(sock, (char*)"ERR 164 cannot use Challenge Key mode with LDAP mode.\r\n", CRYPT_SharedKey, CRYPT_Type);
            DEBUG_MODE PRINT_MESG("ERR 164 cannot use Challenge Key mode with LDAP mode.\n");
            return 164;
        }
    }

    //
    else if (!strcmp("NOCHLNG", (const char*)operand.buf)) {
        if (Use_isNet_Crypt==TRUE) {
            No_isNet_Chlng = TRUE;
            tcp_send_crypt_mesg(sock, (char*)"OK\r\n", CRYPT_SharedKey, CRYPT_Type);
        }
        else {
            tcp_send_crypt_mesg(sock, (char*)"ERR 165 both No Challenge Key mode and No Crypt mode are not used.\r\n", CRYPT_SharedKey, CRYPT_Type);
            DEBUG_MODE PRINT_MESG("ERR 165 both No Challenge Key mode and No Crypt mode are not used.\n");
            return 165;
        }
    }

    //
    else {
        tcp_send_crypt_mesg(sock, (char*)"ERR 169 Unkown KEYEX operand.\n\r", CRYPT_SharedKey, CRYPT_Type);
        DEBUG_MODE PRINT_MESG("ERR 169 Unkown KEYEX operand.\r");
        return 169;
    }

    return 0;
}


/**
int  command_CRYPT(Buffer operand, Buffer comment, int sock)

CRYPTコマンドを処理する．サーバ側処理．

暗号化方法を変えた場合は，この関数の終了（OK返答）直後から新しい手法に変わる．

オペランド
<ul>
<li>@b AES128CBC, @b 3DES3CBC: 暗号化方法を設定する．</li>
<li>@b RESET: 暗号化を止める．OK は暗号化したまま返し，その後は平文になる（共有鍵は残す）．
  以前の版は OK を返すだけで暗号化を続けていた．</li>
</ul>

@param  operand  コマンドのオペランド
@param  comment  コマンドのコメント
@param  sock     クライアントへのソケット

@retval 0        成功
@retval 正の値   エラー番号（ERR の返答を試みる．ERR の送信に失敗してもエラー番号を返す）
@retval JBXL_NET_SEND_ERROR  OK の返答を最後まで送れなかった（負の値）．暗号化の状態は変えない．
                             クライアントと状態が食い違っている可能性があるので，呼び出し側（サーバのコマンド受信ループ）は
                             接続を終了すること．

@par エラー番号
170 - 179．暗号化の初期化に失敗した場合は 178 を返し，暗号化方法は変えない．
*/
int  command_CRYPT(Buffer operand, Buffer comment, int sock)
{
    UNUSED(comment);

    if (CRYPT_SharedKey==NULL || CRYPT_SharedKey->buf==NULL) {
        tcp_send_crypt_mesg(sock, (char*)"ERR 171 No Shared Key.\r\n", NULL, NULL);
        DEBUG_MODE PRINT_MESG("ERR 171 No Shared Key.\n");
        return 171;
    }

    int type = 0;
    if (operand.buf!=NULL) {
        if      (!strcmp("AES128CBC", (const char*)operand.buf)) type = SSL_AES128CBC;     // AES 128bit CBC
        else if (!strcmp("3DES3CBC",  (const char*)operand.buf)) type = SSL_3DES3CBC;      // 3DES 3key CBC
    }

    if (type!=0) {
        EVP_CIPHER* cipher = init_EVPAPI_Buffer(type);
        if (cipher==NULL) {
            tcp_send_crypt_mesg(sock, (char*)"ERR 178 cannot initialize the cipher.\r\n", CRYPT_SharedKey, CRYPT_Type);
            DEBUG_MODE PRINT_MESG("ERR 178 cannot initialize the cipher.\n");
            return 178;
        }
        // 返答は元の方法で暗号化する．最後まで送れた場合だけ切り替える
        if (tcp_send_crypt_mesg(sock, (char*)"OK\r\n", CRYPT_SharedKey, CRYPT_Type)<=0) {
            free_EVP_CIPHER(&cipher);
            DEBUG_MODE PRINT_MESG("CRYPT: cannot send the answer.\n");
            return JBXL_NET_SEND_ERROR;             // 接続を終了すべきエラー（エラー番号とは区別する）
        }
        free_EVP_CIPHER(&CRYPT_Type);
        CRYPT_Type = cipher;
    }
    else if (operand.buf!=NULL && !strcmp("RESET", (const char*)operand.buf)) {   // RESET: 暗号化中止
        // 返答は元の方法で暗号化する．最後まで送れた場合だけ平文にする
        if (tcp_send_crypt_mesg(sock, (char*)"OK\r\n", CRYPT_SharedKey, CRYPT_Type)<=0) {
            DEBUG_MODE PRINT_MESG("CRYPT: cannot send the answer.\n");
            return JBXL_NET_SEND_ERROR;             // 接続を終了すべきエラー（エラー番号とは区別する）
        }
        free_EVP_CIPHER(&CRYPT_Type);                                                // 以後は平文
    }
    else {
        tcp_send_crypt_mesg(sock, (char*)"ERR 179 Unkown CRYPT operand.\r\n", CRYPT_SharedKey, CRYPT_Type);
        DEBUG_MODE PRINT_MESG("ERR 179 Unkown CRYPT operand.\n");
        return 179;
    }

    return 0;
}

