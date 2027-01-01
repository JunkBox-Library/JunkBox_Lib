#ifndef  DISABLE_MYSQL

#ifndef  __JBXL_MYSQL_TOOL_H_
#define  __JBXL_MYSQL_TOOL_H_

/**
@brief   MySQL への接続と切断を行う関数の宣言
@file    mysql_tool.h
@author  Fumi.Iseki (C)

@par コンパイルオプション
<code>-I/usr/local/mysql/include -L/usr/local/mysql/lib/mysql -lmysqlclient</code>
*/ 

//#include "common.h"
//#include "tlist.h"
#include "xtools.h"

#include <mysql/mysql.h>


#define SQL_CONF_FILE        "/etc/my.cnf"
#define SQL_DEFAULT_TIMEOUT  10


MYSQL* sql_open(char* hostname, char* dbname, char* username, char* passwd, unsigned int tmot);
void   sql_close(MYSQL* mysql);


#endif      // _MYSQL_TOOL_H
#endif      // DISABLE_MYSQL

