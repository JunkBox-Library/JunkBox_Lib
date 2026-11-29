/**
@brief   MySQL用ライブラリ
@file    mysql_tool.c
@author  Fumi.Iseki (C)

@par ライブラリ
--L/usr/local/mysql/lib/mysql -lmysqlclient 
*/


#include "mysql_tool.h"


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


void  sql_close(MYSQL* mysql)
{
    if (mysql!=NULL) mysql_close(mysql);

    return;
}

