/**
@brief    MySQL のサーバに接続し，表の内容を表示するサンプルプログラム
@file     sql_test.c

接続先は，次の環境変数で指定する．一つでも設定されていない場合は，接続せずに終了する．
<ul>
<li>JBXL_SQL_HOST    サーバ名．"サーバ名:ポート番号" の形式も可</li>
<li>JBXL_SQL_DB      データベース名</li>
<li>JBXL_SQL_USER    ユーザ名</li>
<li>JBXL_SQL_PASSWD  パスワード</li>
</ul>
*/

#include "mysql_tool.h"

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
    MYSQL_RES* result;
    MYSQL_ROW  row;

    char* host   = get_env_value("JBXL_SQL_HOST");
    char* dbname = get_env_value("JBXL_SQL_DB");
    char* user   = get_env_value("JBXL_SQL_USER");
    char* passwd = get_env_value("JBXL_SQL_PASSWD");
    if (host==NULL || dbname==NULL || user==NULL || passwd==NULL) exit(1);

    MYSQL* mysql = sql_open(host, dbname, user, passwd, 1);
    if (mysql==NULL) {
        printf("Fail Connect\n");
        exit(1);
    }


    int query_res = mysql_query(mysql, "select * from regions");
    if (query_res==0) {
        result = mysql_store_result(mysql);
        if (result!=NULL) {
            int num_rows = mysql_num_rows(result);
            int num_flds = mysql_num_fields(result);

            while(row = mysql_fetch_row(result)) {
                int i;
                for (i=0; i< num_flds; i++) {
                    printf("%s\t", row[i]);
                }
                printf("\n");
            }
            mysql_free_result(result);
        }
    }


    sql_close(mysql);

    return 0;
}
