/**
@brief    Berkeley DB の簡易データベースの全データを取得して表示する試験プログラム
@file     db3.c
*/

#include "fdb.h"


main()
{
    tList* lt = get_all_fdb_data_file("DB");

    print_tList(stderr, lt);
    del_tList(&lt);
}

