/**
@brief    標準入力の XML を解析し，整形して表示するツール
@file     printxml.c
*/

#include "txml.h"

/**
    XMLパース&表示プログラム
*/

int main(int argc, char** argv)
{
    int  i;
    Buffer buf;
    tTree* tt;

    int  mode = 3, dflg = OFF;
    
    for (i=1; i<argc; i++) {
        if      (!strcmp(argv[i],"-0"))  mode = 0;
        else if (!strcmp(argv[i],"-1"))  mode = 1;
        else if (!strcmp(argv[i],"-2"))  mode = 2;
        else if (!strcmp(argv[i],"-d"))  dflg = ON;
        else if (!strcmp(argv[i],"-h"))  {fprintf(stdout, "Usage ... %s [-0] [-1] [-2] [-d] [-h]\n", argv[0]); exit(0);}
    }

    if (dflg) print_message("reading data from stdin.....\n");
    buf = make_Buffer(BUFSZ);
    if (buf.buf==NULL) {
        fprintf(stderr, "No more memory!\n");
        exit(1);
    }
    int ret = read_lines_Buffer(&buf, stdin);
    if (ret<0) {
        fprintf(stderr, "Cannot read data from stdin: ");
        jbxl_fprint_state(stderr, ret);
        free_Buffer(&buf);
        exit(1);
    }

    if (dflg) print_message("parsing read data.....\n");
    tt = xml_parse((char*)buf.buf);
    free_Buffer(&buf);
    if (tt==NULL) {
        fprintf(stderr, "Cannot parse XML data\n");
        exit(1);
    }

    print_xml(stdout, tt, mode);

    // 解析エラーの場合は，解析できた部分を表示したうえでエラー終了する．
    int state = tt->state;
    del_xml(&tt);
    if (state<0) {
        jbxl_print_state(state);
        exit(1);
    }

    return 0;
}
