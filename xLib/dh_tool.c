/**
@brief   OpenSSL を使った Diffie-Hellman 鍵交換の，鍵の生成，公開鍵 (SPKI) の入出力，共有鍵の計算
@file
@author  Fumi.Iseki (C)

ENABLE_SSL が定義されている場合だけ有効になる．OpenSSL 3 以降と，それより前の版では異なる処理を使用する．

@par ライブラリ
<code>-L/usr/local/ssl/lib -lssl -lcrypto</code>@n
<code>-L/usr/lib64 -lssl -lcrypto -lcrypt</code>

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

#include "dh_tool.h"


#ifdef ENABLE_SSL

/*
###############################################################################################
for OpenSSL3
see https://stackoverflow.com/questions/71551116/openssl-3-diffie-hellman-key-exchange-c
see https://github.com/eugen15/diffie-hellman-cpp
###############################################################################################
*/


#if OPENSSL_VERSION_NUMBER >= 0x30000000L

#include <openssl/param_build.h>

///////////////////////////////////////////////////////////////////////////////////////////////////////////
//  Diffie-Hellman 鍵交換法
//     OpenSSL v3.x
//

/**
static OSSL_PARAM*  jbxl_dh_build_params(BIGNUM* p, BIGNUM* g, BIGNUM* pub, BIGNUM* priv)

BIGNUM から DH鍵用の OSSL_PARAM 配列を作成する．for OpenSSL3

OSSL_PARAM_BN() マクロはネイティブエンディアンのバイト列へのポインタを要求するため，
BIGNUM* を直接渡すことはできない．そのため OSSL_PARAM_BLD を使用する．

@param  p     P鍵．必須．
@param  g     G鍵．必須．
@param  pub   公開鍵(Y鍵)．NULL可．
@param  priv  秘密鍵．NULL可．priv を指定する場合は pub も必須．
@return OSSL_PARAM 配列へのポインタ．要 OSSL_PARAM_free(). エラーの場合は NULL．
*/
static OSSL_PARAM*  jbxl_dh_build_params(BIGNUM* p, BIGNUM* g, BIGNUM* pub, BIGNUM* priv)
{
    OSSL_PARAM*     prm = NULL;
    OSSL_PARAM_BLD* bld = NULL;

    if (p==NULL || g==NULL) return NULL;

    bld = OSSL_PARAM_BLD_new();
    if (bld==NULL) return NULL;

    if (OSSL_PARAM_BLD_push_BN(bld, OSSL_PKEY_PARAM_FFC_P, p) &&
        OSSL_PARAM_BLD_push_BN(bld, OSSL_PKEY_PARAM_FFC_G, g) &&
        (pub ==NULL || OSSL_PARAM_BLD_push_BN(bld, OSSL_PKEY_PARAM_PUB_KEY,  pub)) &&
        (priv==NULL || OSSL_PARAM_BLD_push_BN(bld, OSSL_PKEY_PARAM_PRIV_KEY, priv))) {
        prm = OSSL_PARAM_BLD_to_param(bld);
    }
    OSSL_PARAM_BLD_free(bld);

    return prm;
}


/**
static EVP_PKEY*  jbxl_dh_keygen(EVP_PKEY* param_key)

ドメインパラメータ(P,G)を持つ EVP_PKEY から鍵ペア（公開鍵，秘密鍵）を生成する．for OpenSSL3

@param  param_key  ドメインパラメータを持つ EVP_PKEY．この関数内では解放しない．
@return 鍵ペアを持つ EVP_PKEY へのポインタ．要 EVP_PKEY_free(). エラーの場合は NULL．
*/
static EVP_PKEY*  jbxl_dh_keygen(EVP_PKEY* param_key)
{
    EVP_PKEY*     dhkey = NULL;
    EVP_PKEY_CTX* ctx   = NULL;

    if (param_key==NULL) return NULL;

    ctx = EVP_PKEY_CTX_new_from_pkey(NULL, param_key, NULL);
    if (ctx==NULL) return NULL;

    if (EVP_PKEY_keygen_init(ctx)<=0 || EVP_PKEY_keygen(ctx, &dhkey)<=0) {
        dhkey = NULL;
    }
    EVP_PKEY_CTX_free(ctx);

    return dhkey;
}


/**
EVP_PKEY*  JBXL_DH_new(OSSL_PARAM* params, int mode)

DH Key の生成．for OpenSSL3

@param  params  DHの鍵パラメータ．NULL の場合は新たにパラメータ(P,G)を生成する．
@param  mode    params!=NULL の場合
                <ul>
                <li>1: params の内容（P,G,公開鍵[,秘密鍵]）をそのまま取り込む．</li>
                <li>2: params の P,G をドメインパラメータとして取り込み，新たに鍵ペアを生成する．
                params==NULL の場合は 鍵長(Bit)．512/1024/2048 を指定．その他の値は 2048 とする．</li>
                </ul>
@return EVP_PKEY へのポインタ．要 EVP_PKEY_free(). エラーの場合は NULL．
*/
EVP_PKEY*  JBXL_DH_new(OSSL_PARAM* params, int mode)
{
    EVP_PKEY*     dhkey     = NULL;
    EVP_PKEY*     param_key = NULL;
    EVP_PKEY_CTX* ctx       = NULL;

    //
    // params の取り込み
    if (params!=NULL) {
        int selection;
        if      (mode==1) selection = EVP_PKEY_KEYPAIR;
        else if (mode==2) selection = EVP_PKEY_KEY_PARAMETERS;
        else return NULL;

        ctx = EVP_PKEY_CTX_new_from_name(NULL, "DH", NULL);
        if (ctx==NULL) return NULL;

        if (EVP_PKEY_fromdata_init(ctx)<=0 || EVP_PKEY_fromdata(ctx, &dhkey, selection, params)<=0) {
            dhkey = NULL;
        }
        EVP_PKEY_CTX_free(ctx);
        if (dhkey==NULL || mode==1) return dhkey;

        // mode==2: P,G から鍵ペアを生成
        param_key = dhkey;
        dhkey = jbxl_dh_keygen(param_key);
        EVP_PKEY_free(param_key);
        return dhkey;
    }

    //
    // パラメータ(P,G)の生成
    if (mode!=512 && mode!=1024) mode = 2048;

    ctx = EVP_PKEY_CTX_new_id(EVP_PKEY_DH, NULL);
    if (ctx==NULL) return NULL;

    if (EVP_PKEY_paramgen_init(ctx)<=0 ||
        EVP_PKEY_CTX_set_dh_paramgen_prime_len(ctx, mode)<=0 ||
        EVP_PKEY_CTX_set_dh_paramgen_generator(ctx, DH_GENERATOR_2)<=0 ||
        EVP_PKEY_paramgen(ctx, &param_key)<=0) {
        EVP_PKEY_CTX_free(ctx);
        return NULL;
    }
    EVP_PKEY_CTX_free(ctx);

    // 鍵ペアの生成
    dhkey = jbxl_dh_keygen(param_key);
    EVP_PKEY_free(param_key);

    return dhkey;
}


/**
static Buffer  jbxl_dh_spki(EVP_PKEY** p_dhkey)

DH鍵から公開鍵の完全な情報（X.509の SubjectPublicKeyInfo）のDER形式を作成する．for OpenSSL3

OpenSSL v1.x 版と同じく join_DHpubkey() で作成し，バージョンによらず同じ形式の SPKI を出力する．
i2d_PUBKEY() の出力とは次の点が異なる．
  <ul>
  <li>DHパラメータに [INT P-keysize - 1] が付く．</li>
  <li>Y鍵の INTEGER に符号用の 0x00 が付かない．</li>
  </ul>

失敗した場合は *p_dhkey を解放し，NULL を設定する．

@param  p_dhkey  DH鍵へのポインタ．
@return DER形式の公開鍵情報．
*/
static Buffer  jbxl_dh_spki(EVP_PKEY** p_dhkey)
{
    int       sz;
    Buffer    pk = init_Buffer();
    Buffer    pp = init_Buffer();               // DHパラメタ(P,G鍵)の DER形式
    Buffer    px = init_Buffer();               // Y鍵（バイナリ）
    BIGNUM*   dhp_bn = NULL;
    BIGNUM*   dhg_bn = NULL;
    BIGNUM*   pub_bn = NULL;
    EVP_PKEY* param_key = NULL;

    if (p_dhkey==NULL || *p_dhkey==NULL) return pk;

    EVP_PKEY_get_bn_param(*p_dhkey, OSSL_PKEY_PARAM_FFC_P,   &dhp_bn);
    EVP_PKEY_get_bn_param(*p_dhkey, OSSL_PKEY_PARAM_FFC_G,   &dhg_bn);
    EVP_PKEY_get_bn_param(*p_dhkey, OSSL_PKEY_PARAM_PUB_KEY, &pub_bn);

    // P,G だけを持つ鍵を作り，i2d_DHparams() 相当の [SEQ [INT P][INT G]] を得る
    if (dhp_bn!=NULL && dhg_bn!=NULL) {
        OSSL_PARAM* prm = jbxl_dh_build_params(dhp_bn, dhg_bn, NULL, NULL);
        if (prm!=NULL) {
            EVP_PKEY_CTX* ctx = EVP_PKEY_CTX_new_from_name(NULL, "DH", NULL);
            if (ctx!=NULL && EVP_PKEY_fromdata_init(ctx)>0) {
                if (EVP_PKEY_fromdata(ctx, &param_key, EVP_PKEY_KEY_PARAMETERS, prm)<=0) param_key = NULL;
            }
            EVP_PKEY_CTX_free(ctx);
            OSSL_PARAM_free(prm);
        }
    }
    if (param_key!=NULL) {
        sz = i2d_KeyParams(param_key, NULL);
        if (sz>0) pp = make_Buffer(sz);
        if (pp.buf!=NULL) {
            unsigned char* p = pp.buf;
            pp.vldsz = i2d_KeyParams(param_key, &p);
        }
        EVP_PKEY_free(param_key);
    }

    // Y鍵
    if (pub_bn!=NULL) {
        px = make_Buffer(BN_num_bytes(pub_bn));
        if (px.buf!=NULL) px.vldsz = BN_bn2bin(pub_bn, px.buf);
    }

    if (pp.buf!=NULL && pp.vldsz>0 && px.buf!=NULL && px.vldsz>0) {
        pk = join_DHpubkey(pp, px);                 // pp -> DHパラメタ(P,G鍵),  px-> Y鍵
        if (pk.buf!=NULL && pk.vldsz<=0) free_Buffer(&pk);
    }

    free_Buffer(&pp);
    free_Buffer(&px);
    BN_free(dhp_bn);
    BN_free(dhg_bn);
    BN_free(pub_bn);

    if (pk.buf==NULL) {
        pk = init_Buffer();
        EVP_PKEY_free(*p_dhkey);
        *p_dhkey = NULL;
    }

    return pk;
}


/**
Buffer  gen_DHspki(int ks, EVP_PKEY** p_dhkey)

Diffie-Hellman の鍵を生成し,公開鍵の完全な情報（X.509の SubjectPublicKeyInfo）のDER形式で返す．@n
p_dhkey に DHの鍵パラメータが返る．

for OpenSSL3

@param  ks      鍵長(Bit)．512/1024/2048 を指定．
@param  p_dhkey DHの鍵パラメータが返る．要 EVP_PKEY_free().
@return DER形式の公開鍵情報．
*/
Buffer  gen_DHspki(int ks, EVP_PKEY** p_dhkey)
{
    Buffer pk = init_Buffer();

    if (p_dhkey==NULL) return pk;
    if (*p_dhkey!=NULL) {
        EVP_PKEY_free(*p_dhkey);
        *p_dhkey = NULL;
    }
    if (ks<=0) ks = 2048;

    //DEBUG_MODE PRINT_MESG("Generate parameters and key.\n");
    *p_dhkey = JBXL_DH_new(NULL, ks);
    if (*p_dhkey==NULL) return pk;

    //DEBUG_MODE PRINT_MESG("Make SPKI.\n");
    pk = jbxl_dh_spki(p_dhkey);

    return pk;
}


/**
Buffer  gen_DHspki_fs(Buffer pki, EVP_PKEY** p_dhkey)

Generate DH SPKI from Server's SPKI.

サーバの公開鍵の情報（X.509の SubjectPublicKeyInfo, DER形式）の中の P,G鍵から
自分の公開鍵情報（X.509 SPKI, DER形式）を作り出す．@n

for OpenSSL3

@param  pki     相手の公開鍵情報（DER形式）
@param  p_dhkey DHの鍵パラメータが返る．要 JBXL_DH_free().
@return 自分の公開鍵の情報（X.509の SubjectPublicKeyInfo, DER形式）
*/
Buffer  gen_DHspki_fs(Buffer pki, EVP_PKEY** p_dhkey)
{
    Buffer      pk  = init_Buffer();
    Buffer      pkey, gkey;
    BIGNUM*     dhp_bn = NULL;
    BIGNUM*     dhg_bn = NULL;
    OSSL_PARAM* prm    = NULL;

    if (p_dhkey==NULL) return pk;
    if (*p_dhkey!=NULL) {
        JBXL_DH_free(*p_dhkey);
        *p_dhkey = NULL;
    }

    pkey = get_DHPkey(pki);
    gkey = get_DHGkey(pki);
    if (pkey.buf!=NULL && gkey.buf!=NULL) {
        dhp_bn = BN_bin2bn((const unsigned char*)(pkey.buf), pkey.vldsz, NULL);
        dhg_bn = BN_bin2bn((const unsigned char*)(gkey.buf), gkey.vldsz, NULL);
    }
    free_Buffer(&pkey);
    free_Buffer(&gkey);

    prm = jbxl_dh_build_params(dhp_bn, dhg_bn, NULL, NULL);
    BN_free(dhp_bn);                                // BN_free(NULL) は何もしない
    BN_free(dhg_bn);
    if (prm==NULL) return pk;

    *p_dhkey = JBXL_DH_new(prm, 2);                 // P,G を取り込んで鍵ペアを生成
    OSSL_PARAM_free(prm);
    if (*p_dhkey==NULL) return pk;

    pk = jbxl_dh_spki(p_dhkey);

    return pk;
}


/**
Buffer  read_DHspki_with_private(FILE* fp, EVP_PKEY** p_dhkey)

Diffie-Hellman の公開鍵情報（X.509の SubjectPublicKeyInfo）とプライペート鍵をファイルから読み込む．

@param  fp      ファイルポインタ
@param  p_dhkey DHの鍵パラメータが返る．要 JBXL_DH_free(). OpenSSL3 の場合は EVP_PKEY**
@return 読み込んだ鍵情報．失敗した場合は buf が NULL の Buffer．
*/
Buffer  read_DHspki_with_private(FILE* fp, EVP_PKEY** p_dhkey)
{
    unsigned int  md;
    Buffer  pp, pv, pk, gk, yk;
    BIGNUM* dhp_bn = NULL;
    BIGNUM* dhg_bn = NULL;
    BIGNUM* dhy_bn = NULL;
    BIGNUM* prv_bn = NULL;
    OSSL_PARAM* prm = NULL;

    pp = init_Buffer();
    if (fp==NULL || p_dhkey==NULL) return pp;
    if (*p_dhkey!=NULL) {
        JBXL_DH_free(*p_dhkey);
        *p_dhkey = NULL;
    }

    // SPKI の読み込み
    md = JBXL_FIO_SPKI | JBXL_FIO_ORIGINAL;
    pp = read_tagged_Buffer(fp, &md);
    if (pp.buf==NULL) return pp;

    pk = get_DHPkey(pp);
    gk = get_DHGkey(pp);
    yk = get_DHYkey(pp);
    if (pk.buf!=NULL && gk.buf!=NULL && yk.buf!=NULL) {
        dhp_bn = BN_bin2bn((const unsigned char*)(pk.buf), pk.vldsz, NULL);
        dhg_bn = BN_bin2bn((const unsigned char*)(gk.buf), gk.vldsz, NULL);
        dhy_bn = BN_bin2bn((const unsigned char*)(yk.buf), yk.vldsz, NULL);
    }
    free_Buffer(&pk);
    free_Buffer(&gk);
    free_Buffer(&yk);

    // Private KEY の読み込み
    if (dhp_bn!=NULL && dhg_bn!=NULL && dhy_bn!=NULL) {
        md = JBXL_FIO_PRIV_KEY | JBXL_FIO_ORIGINAL;
        pv = read_tagged_Buffer(fp, &md);
        if (pv.buf!=NULL) {
            prv_bn = BN_bin2bn((const unsigned char*)(pv.buf), pv.vldsz, NULL);
            OPENSSL_cleanse(pv.buf, pv.bufsz);      // 秘密鍵をメモリ上から消去
        }
        free_Buffer(&pv);
    }

    // 鍵の作成
    if (prv_bn!=NULL) {
        prm = jbxl_dh_build_params(dhp_bn, dhg_bn, dhy_bn, prv_bn);
        if (prm!=NULL) {
            *p_dhkey = JBXL_DH_new(prm, 1);
            OSSL_PARAM_free(prm);
        }
    }

    BN_free(dhp_bn);
    BN_free(dhg_bn);
    BN_free(dhy_bn);
    BN_clear_free(prv_bn);

    if (*p_dhkey==NULL) {
        free_Buffer(&pp);
        pp = init_Buffer();
    }

    return  pp;
}


/**
Buffer  get_DHprivatekey(EVP_PKEY* dhkey)

DH鍵 dh からプライベート鍵を取り出して返す．

@param  dhkey  DH鍵．
@return プライベート鍵
*/
Buffer  get_DHprivatekey(EVP_PKEY* dhkey)
{
    Buffer  pv = init_Buffer();
    BIGNUM* priv_key = NULL;

    if (dhkey==NULL) return pv;

    if (EVP_PKEY_get_bn_param(dhkey, OSSL_PKEY_PARAM_PRIV_KEY, &priv_key)<=0 || priv_key==NULL) {
        return pv;
    }

    int sz = BN_num_bytes(priv_key);
    pv = make_Buffer(sz);
    if (pv.buf!=NULL) {
        pv.vldsz = BN_bn2bin(priv_key, pv.buf);
    }

    BN_clear_free(priv_key);
    return pv;
}


/**
Buffer  get_DHsharedkey_fY(Buffer ykey, JBXL_DH* dhkey)

相手の（Diffie-Hellman の）Y鍵とDH Key（自分の鍵情報）を元に共通鍵を作り出す．

dhkkey には gen_DHspki(), gen_DHspki_fs() または get_DHspki_ff() によって全てのパラメータ
（P,G,Y,秘密鍵）が設定されていなければならない．

共通鍵の先頭の 0x00 は詰められる（v1 の DH_compute_key() と同じ動作）．

@param  ykey   相手の Y鍵（公開鍵）
@param  dhkey  自分の DH鍵
@return 共通鍵（バイナリ）

参考：man -M /usr/local/ssl/man bn, EVP_PKEY_derive
*/
Buffer get_DHsharedkey_fY(Buffer ykey, JBXL_DH* dhkey)
{
    Buffer        buf     = init_Buffer();
    EVP_PKEY_CTX* ctx     = NULL;
    EVP_PKEY*     peerkey = NULL;
    BIGNUM*       dhp_bn  = NULL;
    BIGNUM*       dhg_bn  = NULL;
    BIGNUM*       dhy_bn  = NULL;
    OSSL_PARAM*   prm     = NULL;
    size_t        sz      = 0;

    if (dhkey==NULL || ykey.buf==NULL || ykey.vldsz<=0) return buf;

    // 相手の Y鍵と 自分の P,G鍵から 相手の EVP_PKEY を作成
    dhy_bn = BN_bin2bn((const unsigned char*)ykey.buf, ykey.vldsz, NULL);
    EVP_PKEY_get_bn_param(dhkey, OSSL_PKEY_PARAM_FFC_P, &dhp_bn);
    EVP_PKEY_get_bn_param(dhkey, OSSL_PKEY_PARAM_FFC_G, &dhg_bn);

    if (dhy_bn!=NULL) {
        prm = jbxl_dh_build_params(dhp_bn, dhg_bn, dhy_bn, NULL);
        if (prm!=NULL) {
            peerkey = JBXL_DH_new(prm, 1);
            OSSL_PARAM_free(prm);
        }
    }
    BN_free(dhp_bn);
    BN_free(dhg_bn);
    BN_free(dhy_bn);
    if (peerkey==NULL) return buf;

    // 共通鍵の計算
    ctx = EVP_PKEY_CTX_new(dhkey, NULL);
    if (ctx!=NULL &&
        EVP_PKEY_derive_init(ctx)>0 &&
        EVP_PKEY_CTX_set_dh_pad(ctx, 0)>0 &&            // v1 の DH_compute_key() と同じく 0x00 を詰める
        EVP_PKEY_derive_set_peer(ctx, peerkey)>0 &&
        EVP_PKEY_derive(ctx, NULL, &sz)>0 && sz>0) {

        buf = make_Buffer((int)sz);
        if (buf.buf!=NULL) {
            if (EVP_PKEY_derive(ctx, buf.buf, &sz)>0) {
                buf.vldsz = (int)sz;
            }
            else {
                free_Buffer(&buf);
                buf = init_Buffer();
            }
        }
        else {
            buf = init_Buffer();
        }
    }

    EVP_PKEY_CTX_free(ctx);                             // EVP_PKEY_CTX_free(NULL) は何もしない
    EVP_PKEY_free(peerkey);

    return buf;
}

#else


///////////////////////////////////////////////////////////////////////////////////////////////////////////
//  Diffie-Hellman 鍵交換法 
//     OpenSSL v1.x
//

/**
Buffer  gen_DHspki(int ks, JBXL_DH** p_dhkey)

Diffie-Hellman の鍵を生成し,公開鍵の完全な情報（X.509の SubjectPublicKeyInfo）のDER形式で返す．@n
p_dhkey に DHの鍵パラメータが返る．

@param  ks      鍵長(Bit)．512/1024/2048 を指定．
@param  p_dhkey DHの鍵パラメータが返る．要 JBXL_DH_free().
                鍵の生成に失敗した場合は *p_dhkey==NULL になる．
@return DER形式の公開鍵情報．失敗した場合は buf==NULL
*/
Buffer  gen_DHspki(int ks, JBXL_DH** p_dhkey)
{
    int  sz, n, code;
    Buffer px, pp, pk;

    pk = init_Buffer();
    if (p_dhkey==NULL) return pk;
    if (ks<=0) ks = 2048;

    //if (!RAND_load_file("/dev/random", 1024)) return pk;
    //DEBUG_MODE PRINT_MESG("Load /dev/urandom.\n");
    if (!RAND_load_file("/dev/urandom", 1024)) return pk;

    //DEBUG_MODE PRINT_MESG("Generate parameters.\n");
    do {
        if (*p_dhkey!=NULL) JBXL_DH_free(*p_dhkey);

#if OPENSSL_VERSION_NUMBER >= 0x10101000L
        *p_dhkey = DH_new();
        if (*p_dhkey==NULL) return pk;
        n = DH_generate_parameters_ex(*p_dhkey, ks, DH_GENERATOR_2, NULL);
#else
        *p_dhkey = DH_generate_parameters(ks, DH_GENERATOR_2, NULL, NULL);
        n = (*p_dhkey!=NULL) ? 1 : 0;
#endif
        if (n!=1) {                                 // パラメータを生成できない場合は，何度試しても同じなので止める
            if (*p_dhkey!=NULL) JBXL_DH_free(*p_dhkey);
            *p_dhkey = NULL;
            return pk;
        }
        n = DH_check(*p_dhkey, &code);
    } while (n!=1 || code!=0);

    //DEBUG_MODE PRINT_MESG("Generate key.\n");
    sz = DH_generate_key(*p_dhkey);                 // 公開鍵(DH->pub_key)と秘密鍵(DH->priv_key)の生成
    if (sz==0) {
        JBXL_DH_free(*p_dhkey);
        *p_dhkey = NULL;
        return pk;
    }

    //DEBUG_MODE PRINT_MESG("Check key size.\n");
    sz = i2d_DHparams(*p_dhkey, NULL);              // パラメタのサイズを検査 
    pp = px = make_Buffer(sz);                      // パラメタを入れるメモリを確保 
    if (pp.buf==NULL) {
        JBXL_DH_free(*p_dhkey);
        *p_dhkey = NULL;
        return pk;
    }
    pp.vldsz = i2d_DHparams(*p_dhkey, &(px.buf));   // パラメタ(P,G鍵)を DER形式へ．pp.bufに格納． 
                                                    // px.bufは破壊される．

#if OPENSSL_VERSION_NUMBER >= 0x10101000L
    const BIGNUM* pub_key = DH_get0_pub_key(*p_dhkey);
    sz = BN_num_bytes(pub_key);
#else
    sz = BN_num_bytes((*p_dhkey)->pub_key);
#endif

    px = make_Buffer(sz);
    if (px.buf==NULL) {
        JBXL_DH_free(*p_dhkey);
        *p_dhkey = NULL;
        free_Buffer(&pp);
        return pk;
    }

#if OPENSSL_VERSION_NUMBER >= 0x10101000L
    px.vldsz = BN_bn2bin(pub_key, px.buf);
#else
    px.vldsz = BN_bn2bin((*p_dhkey)->pub_key, px.buf);
#endif

    pk = join_DHpubkey(pp, px);                    // pp -> DHパラメタ(P,G鍵),  px-> Y鍵

    free_Buffer(&pp);
    free_Buffer(&px);

    return pk;
}


/**
Buffer  gen_DHspki_fs(Buffer pki, JBXL_DH** p_dhkey)

Generate DH SPKI from Server's SPKI.

サーバの公開鍵の情報（X.509の SubjectPublicKeyInfo, DER形式）の中の P,G鍵から
自分の公開鍵情報（X.509 SPKI, DER形式）を作り出す．@n

@param  pki     相手の公開鍵情報（DER形式）
@param  p_dhkey DHの鍵パラメータが返る．要 JBXL_DH_free().
@return 自分の公開鍵の情報（X.509の SubjectPublicKeyInfo, DER形式）
*/
Buffer  gen_DHspki_fs(Buffer pki, JBXL_DH** p_dhkey)
{
    int  sz, n = 0, code;
    Buffer px, pp, pk;
    Buffer pkey, gkey;

    //
    pk = init_Buffer();
    if (p_dhkey==NULL) return pk;
    //
    if (*p_dhkey!=NULL) JBXL_DH_free(*p_dhkey);
    *p_dhkey = DH_new();
    if (*p_dhkey==NULL) return pk;

    pkey = get_DHPkey(pki);
    gkey = get_DHGkey(pki);
    if (pkey.buf==NULL || gkey.buf==NULL) {
        free_Buffer(&pkey);
        free_Buffer(&gkey);
        JBXL_DH_free(*p_dhkey);
        *p_dhkey = NULL;
        return pk;
    }

#if OPENSSL_VERSION_NUMBER >= 0x10101000L
    BIGNUM* dhp_bn = BN_bin2bn((const unsigned char*)(pkey.buf), pkey.vldsz, NULL);
    BIGNUM* dhg_bn = BN_bin2bn((const unsigned char*)(gkey.buf), gkey.vldsz, NULL);
    //
    if (dhp_bn==NULL || dhg_bn==NULL || DH_set0_pqg(*p_dhkey, dhp_bn, NULL, dhg_bn)!=1) {
        BN_free(dhp_bn);                // 設定できなかった BIGNUM は DHkey に所有されない
        BN_free(dhg_bn);
        JBXL_DH_free(*p_dhkey);
        *p_dhkey = NULL;
    }
    //BN_free(dhp_bn);  // DHkeyの中身も消えてしまうので ここでは freeしない
    //BN_free(dhg_bn);
#else
    (*p_dhkey)->p = BN_bin2bn((const unsigned char*)(pkey.buf), pkey.vldsz, NULL);
    (*p_dhkey)->g = BN_bin2bn((const unsigned char*)(gkey.buf), gkey.vldsz, NULL);
#endif

    free_Buffer(&pkey);
    free_Buffer(&gkey);

    //
    if (*p_dhkey!=NULL) n = DH_check(*p_dhkey, &code);
    if (n!=1 || code!=0) {
        if (*p_dhkey!=NULL) JBXL_DH_free(*p_dhkey);
        *p_dhkey = NULL;
        return pk;
    }

    sz = DH_generate_key(*p_dhkey);
    if (sz==0) {
        JBXL_DH_free(*p_dhkey);
        *p_dhkey = NULL;
        return pk;
    }

    //
    sz = i2d_DHparams(*p_dhkey, NULL);                  // パラメタのサイズを検査 
    pp = px = make_Buffer(sz);                          // パラメタを入れるメモリを確保 
    if (pp.buf==NULL) {
        JBXL_DH_free(*p_dhkey);
        *p_dhkey = NULL;
        return pk;
    }
    pp.vldsz = i2d_DHparams(*p_dhkey, &(px.buf));       // パラメタ(P,G鍵)を DER形式へ．pp.bufに格納． 
                                                        // px.bufは破壊される．
#if OPENSSL_VERSION_NUMBER >= 0x10101000L
    const BIGNUM* pub_key = DH_get0_pub_key(*p_dhkey);
    sz = BN_num_bytes(pub_key);
#else
    sz = BN_num_bytes((*p_dhkey)->pub_key);
#endif

    px = make_Buffer(sz);
    if (px.buf==NULL) {
        JBXL_DH_free(*p_dhkey);
        *p_dhkey = NULL;
        free_Buffer(&pp);
        return px;
    }

#if OPENSSL_VERSION_NUMBER >= 0x10101000L
    px.vldsz = BN_bn2bin(pub_key, px.buf);              // 公開鍵(Y鍵)の DER形式 
#else
    px.vldsz = BN_bn2bin((*p_dhkey)->pub_key, px.buf);  // 公開鍵(Y鍵)の DER形式 
#endif

    pk = join_DHpubkey(pp, px);                         // pp -> DHパラメタ(P,G鍵),  px-> Y鍵

    free_Buffer(&pp);
    free_Buffer(&px);

    return pk;
}


/**
Buffer  read_DHspki_with_private(FILE* fp, JBXL_DH** p_dhkey)

Diffie-Hellman の公開鍵情報（X.509の SubjectPublicKeyInfo）とプライペート鍵をファイルから読み込む．

@param  fp      ファイルポインタ 
@param  p_dhkey DHの鍵パラメータが返る．要 JBXL_DH_free(). OpenSSL3 の場合は EVP_PKEY**
                読み込みや鍵の検査に失敗した場合は *p_dhkey==NULL になる．
@return 読み込んだ鍵情報．失敗した場合は buf==NULL
*/
Buffer  read_DHspki_with_private(FILE* fp, JBXL_DH** p_dhkey)
{
    int  n = 0, code;
    unsigned int  md;
    Buffer  pp, pv, pk, gk, yk;

    pp = init_Buffer();
    if (fp==NULL || p_dhkey==NULL) return pp;

    md = JBXL_FIO_SPKI | JBXL_FIO_ORIGINAL;
    pp = read_tagged_Buffer(fp, &md);
    if (pp.buf==NULL) return pp;

    if (*p_dhkey!=NULL) JBXL_DH_free(*p_dhkey);
    *p_dhkey = DH_new();
    if (*p_dhkey==NULL) {
        free_Buffer(&pp);
        return pp;
    }
    
    pk = get_DHPkey(pp);
    gk = get_DHGkey(pp);
    yk = get_DHYkey(pp);

#if OPENSSL_VERSION_NUMBER >= 0x10101000L
    // v1.1.1
    BIGNUM* dhp_bn = BN_bin2bn((const unsigned char*)(pk.buf), pk.vldsz, NULL);
    BIGNUM* dhg_bn = BN_bin2bn((const unsigned char*)(gk.buf), gk.vldsz, NULL);
    BIGNUM* dhy_bn = BN_bin2bn((const unsigned char*)(yk.buf), yk.vldsz, NULL);

    if (dhp_bn!=NULL && dhg_bn!=NULL && dhy_bn!=NULL && DH_set0_pqg(*p_dhkey, dhp_bn, NULL, dhg_bn)==1) {
        if (DH_set0_key(*p_dhkey, dhy_bn, NULL)!=1) {
            BN_free(dhy_bn);
            JBXL_DH_free(*p_dhkey);
            *p_dhkey = NULL;
        }
    }
    else {
        BN_free(dhp_bn);                // 設定できなかった BIGNUM は DHkey に所有されない
        BN_free(dhg_bn);
        BN_free(dhy_bn);
        JBXL_DH_free(*p_dhkey);
        *p_dhkey = NULL;
    }
#else
    // v1.1.0
    (*p_dhkey)->p = BN_bin2bn((const unsigned char*)(pk.buf), pk.vldsz, NULL);
    (*p_dhkey)->g = BN_bin2bn((const unsigned char*)(gk.buf), gk.vldsz, NULL);
    (*p_dhkey)->pub_key = BN_bin2bn((const unsigned char*)(yk.buf), yk.vldsz, NULL);
#endif

    free_Buffer(&pk);
    free_Buffer(&gk);
    free_Buffer(&yk);

    // 鍵のチェック
    if (*p_dhkey!=NULL) n = DH_check(*p_dhkey, &code);
    if (n!=1 || code!=0) {
        if (*p_dhkey!=NULL) JBXL_DH_free(*p_dhkey);
        *p_dhkey = NULL;
        free_Buffer(&pp);
        return pp;
    }

    // Private KEY の読み込み
    md = JBXL_FIO_PRIV_KEY | JBXL_FIO_ORIGINAL;
    pv = read_tagged_Buffer(fp, &md);
    if (pv.buf==NULL) {
        JBXL_DH_free(*p_dhkey);
        *p_dhkey = NULL;
        free_Buffer(&pp);
        return pp;
    }

#if OPENSSL_VERSION_NUMBER >= 0x10101000L
    BIGNUM* priv_key = BN_bin2bn((const unsigned char*)(pv.buf), pv.vldsz, NULL);
    if (priv_key==NULL || DH_set0_key(*p_dhkey, NULL, priv_key)!=1) {
        BN_free(priv_key);
        JBXL_DH_free(*p_dhkey);
        *p_dhkey = NULL;
        free_Buffer(&pv);
        free_Buffer(&pp);
        return pp;
    }
#else
    (*p_dhkey)->priv_key = BN_bin2bn((const unsigned char*)(pv.buf), pv.vldsz, NULL);
#endif

    free_Buffer(&pv);

    return  pp;
}


/**
Buffer  get_DHprivatekey(JBXL_DH* dhkey)

DH鍵 dh からプライベート鍵を取り出して返す．

@param  dhkey  DH鍵．
@return プライベート鍵
*/
Buffer  get_DHprivatekey(JBXL_DH* dhkey)
{
    int    sz;
    Buffer pv;
 
#if OPENSSL_VERSION_NUMBER >= 0x10101000L
    const BIGNUM* priv_key = DH_get0_priv_key(dhkey);
    sz = BN_num_bytes(priv_key);
#else
    sz = BN_num_bytes(dhkey->priv_key);
#endif

    pv = make_Buffer(sz);
    if (pv.buf==NULL) return pv;

#if OPENSSL_VERSION_NUMBER >= 0x10101000L
    pv.vldsz = BN_bn2bin(priv_key, pv.buf);
#else
    pv.vldsz = BN_bn2bin(dhkey->priv_key, pv.buf);
#endif

    return pv;
}


/**
Buffer  get_DHsharedkey_fY(Buffer ykey, JBXL_DH* dhkey)

dhkkey には DH_generate_key(DHkey)（gen_DHspki() または gen_DHspki_fs()でも可）によって全てのパラメータ
（P,G,Y,秘密鍵）が設定されていなければならない． 

@param  ykey   相手の Y鍵（公開鍵）
@param  dhkey  自分の DH鍵（P, G, priv_key が設定されている必要あり）
@return 共通鍵（バイナリ形式の Buffer）

参考：man -M /usr/local/ssl/man bn, EVP_PKEY_derive
*/
Buffer get_DHsharedkey_fY(Buffer ykey, JBXL_DH* dhkey)
{
    int sz;
    Buffer buf;

    buf = init_Buffer();
    if (dhkey == NULL || ykey.buf == NULL || ykey.vldsz <= 0) return buf;

    // 相手の公開鍵 Y を BIGNUM に変換
    BIGNUM* yk = BN_bin2bn((const unsigned char*)(ykey.buf), ykey.vldsz, NULL);
    if (yk == NULL) return buf;

    // 共通鍵のサイズを確保（DH_size は出力バイト数）
    sz = JBXL_DH_size(dhkey);
    buf = make_Buffer(sz);
    if (buf.buf == NULL) {
        BN_free(yk);
        return init_Buffer();
    }

    // 共通鍵を計算
    buf.vldsz = DH_compute_key(buf.buf, yk, dhkey);

    BN_free(yk);

    // エラー時は解放して空のバッファを返す
    if (buf.vldsz <= 0) {
        free_Buffer(&buf);
        return init_Buffer();
    }

    return buf;
}


#endif


///////////////////////////////////////////////////////////////////////////////////////////////////////////
//  Diffie-Hellman 鍵交換法 
//     共通部分
//

/**
Buffer  get_DHspki_ff(char* filename, int ks, JBXL_DH** p_dhkey)

Generate DH SPKI from File.

ファイルから Diffie-Hellman の鍵を読み込む．

ただし以下の場合にはksのサイズの鍵を新たに生成し，ファイルに保存してから返す．
<ol>
<li>ファイルが存在しないか，鍵を読み込めない</li>
<li>ファイルにプライベート鍵が保存されていない</li>
<li>ファイルの中の鍵の長さが ksより短い</li>
</ol>

p_dhkey に DHの鍵パラメータが返る．

@param  filename  鍵が保存されているファイル
@param  ks        新たに生成する場合の鍵長(Bit)．
@param  p_dhkey   DHの鍵パラメータが返る．要 JBXL_DH_free().

@return DER形式の公開鍵情報．
*/
Buffer  get_DHspki_ff(char* filename, int ks, JBXL_DH** p_dhkey)
{
    Buffer  pki;
    FILE*   fp;

    pki = init_Buffer();
    if (filename==NULL || p_dhkey==NULL) return pki;

    if (file_exist(filename)) {
        //DEBUG_MODE PRINT_MESG("Load DH public key. ");
        fp = fopen(filename, "rb");
        if (fp!=NULL) {
            pki = read_DHspki_with_private(fp, p_dhkey);
            fclose(fp);
        }
        //DEBUG_MODE PRINT_MESG("... done.\n");
        if (pki.buf!=NULL) {
#if OPENSSL_VERSION_NUMBER >= 0x30000000L
            BIGNUM* priv_key = NULL;
            if (*p_dhkey!=NULL) EVP_PKEY_get_bn_param(*p_dhkey, OSSL_PKEY_PARAM_PRIV_KEY, &priv_key);
            if (*p_dhkey==NULL || JBXL_DH_size(*p_dhkey)<(ks+7)/8 || priv_key==NULL) free_Buffer(&pki);
            BN_clear_free(priv_key);
#elif OPENSSL_VERSION_NUMBER >= 0x10101000L
            const BIGNUM* priv_key = DH_get0_priv_key(*p_dhkey);
            if (DH_size(*p_dhkey)<(ks+7)/8 || priv_key==NULL) free_Buffer(&pki);              // v1.1.0
#else
            if (DH_size(*p_dhkey)<(ks+7)/8 || (*p_dhkey)->priv_key==NULL) free_Buffer(&pki);    // v1.1.0
#endif
        }
    }

    if (pki.buf==NULL) {
        //DEBUG_MODE PRINT_MESG("Generate DH public key.");
        pki = gen_DHspki(ks, p_dhkey);
        //DEBUG_MODE PRINT_MESG("... done.\n");

        fp = file_chmod_open(filename, (char*)"w", S_IRUSR | S_IWUSR);
        if (fp!=NULL) {
            save_DHspki_with_private(pki, fp, *p_dhkey);
            fclose(fp);
        }
    }

    //DEBUG_MODE {
    //    Buffer enc;
    //    enc = encode_base64_Buffer(pki);
    //    DEBUG_MESG("SPKI = [%s]\n", enc.buf);
    //    free_Buffer(&enc);
    //}
    return pki;
}


/**
int  save_DHspki_with_private(Buffer pki, FILE* fp, JBXL_DH* dhkey)

Diffie-Hellman の公開鍵情報（X.509の SubjectPublicKeyInfo）pkiとプライベート鍵
(dhkeyより取得)をファイルに保存する．公開鍵情報，プライベート鍵の順で書き込まれる．
既にファイルが存在する場合，その内容は上書きされる．

@param  pki   保存する鍵情報（DER）．
@param  fp    ファイルポインタ 
@param  dhkey DH鍵． OpenSSL3 の場合は EVP_PKEY*

@retval TRUE  成功．
@retval FALSE 失敗．ファイルの内容は保証されない．
*/
int  save_DHspki_with_private(Buffer pki, FILE* fp, JBXL_DH* dhkey)
{    
    unsigned int  md;
    Buffer pv;

    if (fp==NULL || dhkey==NULL) return FALSE;

    md = JBXL_FIO_SPKI | JBXL_FIO_ORIGINAL;
    if (!save_tagged_Buffer(pki, fp, md, FALSE)) return FALSE;

    pv = get_DHprivatekey(dhkey);
    if (pv.buf==NULL) return FALSE;

    md = JBXL_FIO_PRIV_KEY | JBXL_FIO_ORIGINAL;
    int ret = save_tagged_Buffer(pv,  fp, md, FALSE);
    free_Buffer(&pv);
    if (!ret) return FALSE;

    return  TRUE;
}


/**
Buffer get_DHsharedkey(Buffer pki, JBXL_DH* dhkey)

相手の公開鍵の情報（X.509の SubjectPublicKeyInfo, DER形式）とDHkey（自分の鍵情報）を元に共通かぎを作り出す．

dhkkey には DH_generate_key(DHkey)（gen_DHspki() または gen_DHspki_fs()でも可）によって全てのパラメータ
（P,G,Y,秘密鍵）が設定されていなければならない． 

@param  pki    相手の公開鍵情報
@param  dhkey  自分の DH鍵
@return 共通鍵（バイナリ）

参考：man -M /usr/local/ssl/man bn
*/
Buffer get_DHsharedkey(Buffer pki, JBXL_DH* dhkey)
{
    Buffer  ykey, skey;
    
    skey = init_Buffer();
    ykey = get_DHYkey(pki);
    if (ykey.buf==NULL) return skey;

    skey = get_DHsharedkey_fY(ykey, dhkey);
    
    free_Buffer(&ykey);
    return skey;
}


/**
Buffer  get_DHYkey(Buffer param)

X.509の SubjectPublicKeyInfo のDER形式から，Diffie-Hellman のY鍵を取り出す． 

@param  param  X.509の SubjectPublicKeyInfo のDER形式
@return Y鍵（バイナリ）

参考：
@code
    [SEQ  [SEQ  [OBJ  Algor]
                [SEQ  [INT  P-key]
                      [INT  G-key]
                      [INT  P-keysize - 1]
                ]
          ]
          [BIT  Seed(0x00)  [INT  Y-key]]
    ]
@endcode
*/
Buffer  get_DHYkey(Buffer param)
{
    int     i, lp, sz=0;
    Buffer  pp;
    pp = init_Buffer();

    sz = skip_DER_node(param, JBXL_ASN1_SEQ_CNSTRCTD, sz, &lp);
    if (sz<0) return pp;

    sz = skip_DER_node(param, JBXL_ASN1_SEQ_CNSTRCTD, sz, &lp);
    if (sz<0) return pp;
    sz = sz + lp;

    sz = skip_DER_node(param, JBXL_ASN1_BIT, sz, &lp);
    if (sz<0) return pp;
    sz++;                        // for Seed(0x00)

    sz = skip_DER_node(param, JBXL_ASN1_INT, sz, &lp);
    if (sz<0) return pp;

    pp = make_Buffer(lp);
    if (pp.buf==NULL) return pp;
    for (i=0; i<lp; i++) pp.buf[i] = param.buf[sz+i];
    pp.vldsz = lp;
    return pp;
}


/**
Buffer  get_DHPkey(Buffer param)

X.509の SubjectPublicKeyInfo のDER形式から，Diffie-Hellman のP鍵を取り出す． 

@param  param  X.509の SubjectPublicKeyInfo のDER形式
@return P鍵（バイナリ）

参考：
@code
    [SEQ  [SEQ  [OBJ  Algor]
                [SEQ  [INT  P-key]
                      [INT  G-key]
                      [INT  P-keysize - 1]
                ]
          ]
          [BIT  Seed(0x00)  [INT  Y-key]]
    ]
@endcode
*/
Buffer  get_DHPkey(Buffer param)
{
    int     i, lp, sz=0;
    Buffer  pp;
    pp = init_Buffer();

    sz = skip_DER_node(param, JBXL_ASN1_SEQ_CNSTRCTD, sz, &lp);
    if (sz<0) return pp;

    sz = skip_DER_node(param, JBXL_ASN1_SEQ_CNSTRCTD, sz, &lp);
    if (sz<0) return pp;

    sz = skip_DER_node(param, JBXL_ASN1_OBJ, sz, &lp);
    if (sz<0) return pp;
    sz = sz + lp;

    sz = skip_DER_node(param, JBXL_ASN1_SEQ_CNSTRCTD, sz, &lp);
    if (sz<0) return pp;

    sz = skip_DER_node(param, JBXL_ASN1_INT, sz, &lp);
    if (sz<0) return pp;

    pp = make_Buffer(lp);
    if (pp.buf==NULL) return pp;
    for (i=0; i<lp; i++) pp.buf[i] = param.buf[sz+i];
    pp.vldsz = lp;
    return pp;
}


/**
Buffer  get_DHGkey(Buffer param)

X.509の SubjectPublicKeyInfo のDER形式から，Diffie-Hellman のG鍵を取り出す． 
普通は 2 か 5．

@param  param  X.509の SubjectPublicKeyInfo のDER形式
@return G鍵（バイナリ）

参考：
@code
    [SEQ  [SEQ  [OBJ  Algor]
                [SEQ  [INT  P-key]
                      [INT  G-key]
                      [INT  P-keysize - 1]
                ]
          ]
          [BIT  Seed(0x00)  [INT  Y-key]]
    ] 
@endcode
*/
Buffer  get_DHGkey(Buffer param)
{
    int     i, lp, sz=0;
    Buffer  pp;
    pp = init_Buffer();

    sz = skip_DER_node(param, JBXL_ASN1_SEQ_CNSTRCTD, sz, &lp);
    if (sz<0) return pp;

    sz = skip_DER_node(param, JBXL_ASN1_SEQ_CNSTRCTD, sz, &lp);
    if (sz<0) return pp;

    sz = skip_DER_node(param, JBXL_ASN1_OBJ, sz, &lp);
    if (sz<0) return pp;
    sz = sz + lp;

    sz = skip_DER_node(param, JBXL_ASN1_SEQ_CNSTRCTD, sz, &lp);
    if (sz<0) return pp;

    sz = skip_DER_node(param, JBXL_ASN1_INT, sz, &lp);
    if (sz<0) return pp;
    sz = sz + lp;

    sz = skip_DER_node(param, JBXL_ASN1_INT, sz, &lp);
    if (sz<0) return pp;

    pp = make_Buffer(lp);
    if (pp.buf==NULL) return pp;
    for (i=0; i<lp; i++) pp.buf[i] = param.buf[sz+i];
    pp.vldsz = lp;
    return pp;
}


/**
Buffer  get_DHalgorism(Buffer param)

X.509の SubjectPublicKeyInfo のDER形式から，アルゴリズム(Algor)を取り出す． 

@param  param  X.509の SubjectPublicKeyInfo のDER形式
@return アルゴリズム（バイナリ）

参考：
@code
    [SEQ  [SEQ  [OBJ  Algor]
                [SEQ  [INT  P-key]
                      [INT  G-key]
                      [INT  P-keysize - 1]
                ]
          ]
          [BIT  Seed(0x00)  [INT  Y-key]]
    ]  
@endcode
*/
Buffer  get_DHalgorism(Buffer param)
{
    int     i, lp, sz=0;
    Buffer  pp;
    pp = init_Buffer();

    sz = skip_DER_node(param, JBXL_ASN1_SEQ_CNSTRCTD, sz, &lp);
    if (sz<0) return pp;

    sz = skip_DER_node(param, JBXL_ASN1_SEQ_CNSTRCTD, sz, &lp);
    if (sz<0) return pp;

    sz = skip_DER_node(param, JBXL_ASN1_OBJ, sz, &lp);
    if (sz<0) return pp;

    pp = make_Buffer(lp);
    if (pp.buf==NULL) return pp;
    for (i=0; i<lp; i++) pp.buf[i] = param.buf[sz+i];
    pp.vldsz = lp;
    return pp;
}


/**
Buffer  join_DHpubkey(Buffer param, Buffer key)

Diffie-Hellman の鍵交換のための X.509の SubjectPublicKeyInfo を取得する．
DHパラメタ(P+G)とDH鍵(Y)のDER形式を結合して,完全な鍵情報のDER形式をつくる．

@param  param  DHパラメータ(P,G鍵)．i2d_DHparams()による DER形式．
@param  key    DH公開鍵(Y鍵)の DER形式．
@return DER形式の公開鍵情報．[[Algor + [P + G + PKeySize]] + [BIT [Y]]]
        param が SEQ でない場合，key が空の場合，またはメモリ不足の場合は buf==NULL


参考： param のデータ形式は
@code
    [SEQ  [INT  P-key]
          [INT  G-key]
    ]
@endcode
である．これと Y-key から 下記のデータを生成する．
@code
    [SEQ  [SEQ  [OBJ  Algor]
                [SEQ  [INT  P-key]
                      [INT  G-key]
                      [INT  P-keysize - 1]
                ]  
          ]
          [BIT(未使用bit無し)  [INT  Y-key]]
    ]  
@endcode

@attention
DHのアルゴリズムは {0x06,0x07,0x2a,0x86,0x48,0xce,0x3e,0x02,0x01} だと思うのだが,RSAのアルゴリズムで動くようだ？
*/
Buffer  join_DHpubkey(Buffer param, Buffer key)
{
//    unsigned char dh_algor[]={0x06,0x07,0x2a,0x86,0x48,0xce,0x3e,0x02,0x01};            // DH  ?
    unsigned char dh_algor[]={0x06,0x09,0x2a,0x86,0x48,0x86,0xf7,0x0d,0x01,0x03,0x01};    // RSA ?
                                            // ↑ RSAアルゴリズム？ 
    int len_dh_algor = 11;

    int ls, lp, la, sz;
    Buffer  px = init_Buffer();
    Buffer  pp = init_Buffer();
    Buffer  pm = init_Buffer();

    if (param.buf==NULL || key.buf==NULL || key.vldsz<=0 || key.vldsz>(INT_MAX-1)/8) return pp;

    // [P鍵 + G鍵] の位置(sz)と長さ(lp)
    sz = skip_DER_node(param, JBXL_ASN1_SEQ_CNSTRCTD, 0, &lp);
    if (sz<0 || lp<0 || sz>param.vldsz || lp>param.vldsz-sz) return pp;

    // [鍵サイズ] → pm 
    px = int2bin_DER(key.vldsz*8-1);
    if (px.buf==NULL) goto failed;
    pm = node2DER(px, JBXL_ASN1_INT);
    free_Buffer(&px);
    if (pm.buf==NULL) goto failed;
    ls = pm.vldsz;

    // param[P鍵 + G鍵] + pm[鍵サイズ] → pm 
    px = make_Buffer(lp+ls); 
    if (px.buf==NULL) goto failed;
    memcpy(px.buf,    param.buf+sz, lp);
    memcpy(px.buf+lp, pm.buf, ls);  
    px.vldsz = lp + ls;
    free_Buffer(&pm);
    pm = node2DER(px, JBXL_ASN1_SEQ_CNSTRCTD); 
    free_Buffer(&px);
    if (pm.buf==NULL) goto failed;
    ls = pm.vldsz;

    // dh_algor[アルゴリズム] + pm[P鍵 + G鍵 + 鍵サイズ] → px 
    la = len_dh_algor; 
    pp = make_Buffer(ls+la); 
    if (pp.buf==NULL) goto failed;
    memcpy(pp.buf,  dh_algor, la);
    memcpy(pp.buf+la, pm.buf, ls);
    pp.vldsz = ls + la;
    free_Buffer(&pm);         
    px = node2DER(pp, JBXL_ASN1_SEQ_CNSTRCTD);
    free_Buffer(&pp);  
    if (px.buf==NULL) goto failed;
    ls = px.vldsz;

    // px[アルゴリズム + P鍵 + G鍵 + 鍵サイズ] + pp[Y鍵] → pm 
    pm = node2DER(key, JBXL_ASN1_INT);
    if (pm.buf==NULL) goto failed;
    pp = node2DER(pm,  JBXL_ASN1_BIT);
    free_Buffer(&pm); 
    if (pp.buf==NULL) goto failed;
    lp = pp.vldsz;
    pm = make_Buffer(ls+lp);
    if (pm.buf==NULL) goto failed;
    memcpy(pm.buf,    px.buf, ls);
    memcpy(pm.buf+ls, pp.buf, lp);
    pm.vldsz = ls + lp;
    free_Buffer(&px);
    free_Buffer(&pp);  

    pp = node2DER(pm, JBXL_ASN1_SEQ_CNSTRCTD);
    free_Buffer(&pm);
    return pp;

failed:
    free_Buffer(&px);
    free_Buffer(&pp);
    free_Buffer(&pm);
    return init_Buffer();
}

#endif
