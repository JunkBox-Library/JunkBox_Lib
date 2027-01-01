/**
@brief    JSON ファイルを解析し，ツリーと JSON の両方の形式で表示する試験プログラム
@file     json_file.c
*/

/*
    JSON TEST Program 
*/


#include "tjson.h"


int main(int argc, char** argv)
{
    if (argc<2) {
        fprintf(stderr, "usage ... %s filename\n", argv[0]);
        exit(1);
    }

    tJson* json = json_parse_file(argv[1], 999);
    if (json==NULL) return 1;

    print_tTree(stdout, json);

    //print_json_opt(stdout, json, "\n", "    ");
	print_json(stdout, json, JSON_INDENT_FORMAT);
    print_message("status = %d\n", json->state);

    return 0;
}




