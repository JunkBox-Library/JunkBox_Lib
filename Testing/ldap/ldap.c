/**
@brief    LDAP サーバに接続し，利用者のパスワードの照合を行う試験プログラム
@file     ldap.c

接続先は，次の環境変数で指定する．一つでも設定されていない場合は，接続せずに終了する．
<ul>
<li>JBXL_LDAP_HOST    サーバ名</li>
<li>JBXL_LDAP_BINDDN  接続に使用する DN</li>
<li>JBXL_LDAP_PASSWD  接続に使用するパスワード</li>
<li>JBXL_LDAP_BASE    検索のベース</li>
<li>JBXL_LDAP_USER    照合する利用者の ID</li>
</ul>

@attention
SSL を使用しないので，パスワードは暗号化されずに送信される．試験専用のサーバと利用者だけに使用し，実用の認証情報は使用しないこと．
*/

#include "common.h"
#include "ldap_tool.h"

#include <stdio.h>
#include <stdlib.h>


/// 環境変数 name の値を返す．設定されていない場合と空の場合は，メッセージを表示して NULL を返す．
static char*  get_env_value(const char* name)
{
    char* value = getenv(name);
    if (value==NULL || value[0]=='\0') {
        fprintf(stderr, "Environment variable %s is not set.\n", name);
        return NULL;
    }
    return value;
}


int main()
{
    char* host   = get_env_value("JBXL_LDAP_HOST");
    char* binddn = get_env_value("JBXL_LDAP_BINDDN");
    char* passwd = get_env_value("JBXL_LDAP_PASSWD");
    char* base   = get_env_value("JBXL_LDAP_BASE");
    char* user   = get_env_value("JBXL_LDAP_USER");
    if (host==NULL || binddn==NULL || passwd==NULL || base==NULL || user==NULL) exit(1);

    JBXL_LDAP_Host* ldap_host = new_LDAP_Host();
    JBXL_LDAP_Dn*   ldap_bind = new_LDAP_Dn();

    read_ldap_config(NULL, ldap_host, ldap_bind);

//////////////////////////////////////////////////////
    copy_s2Buffer(host, &ldap_host->hostname);
    ldap_host->useSSL = FALSE;
    ldap_host->port   = 9000;
    copy_s2Buffer(binddn, &ldap_bind->dnbind);
    copy_s2Buffer(passwd, &ldap_bind->passwd);
    copy_s2Buffer(base, &ldap_bind->base);
////////////////////////////////////////////////////////

    printf("CERT = %d\n", ldap_host->reqCert);
    printf("PORT = %d\n", ldap_host->port);
    if (ldap_host->useSSL==TRUE) printf("use SSL\n");

    LDAP* ld = open_ldap_connection(ldap_host, ldap_bind);
    if (ld==NULL) {
        printf("LDAP Open FAIL\n");
        exit(1);
    }

    int ret;
    ret = simple_check_ldap_passwd(ld, user, NULL, ldap_bind);
    jbxl_fprint_state_jp(stderr, ret);

    close_ldap_connection(ld, &ldap_host, &ldap_bind);

    return 0;
}

