/**
@brief   MySQL クライアントライブラリを使った，データベースへの接続と切断
@file    mysql_tool.c
@author  Fumi.Iseki (C)

検索などの問い合わせは，接続後に MySQL の関数を直接使用する．

@par ライブラリ
<code>-L/usr/local/mysql/lib/mysql -lmysqlclient</code>
*/


#include "mysql_tool.h"


/**
MYSQL*  sql_open(char* hostname, char* dbname, char* username, char* passwd, unsigned int tmot)

MySQL のサーバに接続する．設定ファイル SQL_CONF_FILE があれば，その設定も使う．

@param  hostname  サーバ名．"サーバ名:ポート番号" の形式も可
@param  dbname    データベース名
@param  username  ユーザ名
@param  passwd    パスワード
@param  tmot      接続のタイムアウト（秒）．0 なら SQL_DEFAULT_TIMEOUT
@return MySQL の接続．要 sql_close()．失敗した場合は NULL
*/
MYSQL*  sql_open(char* hostname, char* dbname, char* username, char* passwd, unsigned int tmot)
{
    MYSQL* mysql;
    MYSQL* cnnct;

    unsigned short port;

    if (hostname==NULL || dbname==NULL || username==NULL || passwd==NULL) return NULL;

    Buffer host = make_Buffer_bystr(hostname);
    if (host.buf==NULL) return NULL;

    decomp_hostport(host, NULL, &port);
    char* separator = strchr((char*)host.buf, ':');
    if (separator!=NULL) *separator = '\0';

    if (tmot==0) tmot = SQL_DEFAULT_TIMEOUT;

    mysql = mysql_init(NULL);
    if (mysql==NULL) {
        free_Buffer(&host);
        return NULL;
    }

    if (file_exist(SQL_CONF_FILE)) {
        mysql_options(mysql, MYSQL_READ_DEFAULT_FILE, SQL_CONF_FILE);
    }
    mysql_options(mysql, MYSQL_OPT_CONNECT_TIMEOUT, (char*)&tmot);

    cnnct = mysql_real_connect(mysql, (char*)host.buf, username, passwd, dbname, (int)port, NULL, 0);
    free_Buffer(&host);
    if (cnnct==NULL) {
        mysql_close(mysql);
        return NULL;
    }

    return mysql;
}


/// MySQL の接続を閉じる．NULL なら何もしない．
void  sql_close(MYSQL* mysql)
{
    if (mysql!=NULL) mysql_close(mysql);

    return;
}

