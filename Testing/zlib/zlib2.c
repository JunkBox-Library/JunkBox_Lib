/**
@brief    gz_decode_fp() を使用して，gzip ファイル ZZ を output.txt に展開する試験プログラム
@file     zlib2.c
*/

#include "gz_tool.h"


char fmfn[] = "ZZ";
char tofn[] = "output.txt";

int main()
{
    FILE* infp = fopen(fmfn, "rb");
    if (infp==NULL) {
        return -1;
    }

    FILE* otfp = fopen(tofn, "wb");
    if (otfp==NULL) {
        return -1;
    }

    int sz = gz_decode_fp(infp, otfp);
    print_message("SZ = %d\n", sz);

    fclose(infp);
    fclose(otfp);
    //

}
