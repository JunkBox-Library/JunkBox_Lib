/**
@brief    JPEG 2000 のファイルを readJPEG2KFile() で読み込み，結果の状態を表示する試験プログラム
@file     jp2k.c
*/

/**
 JPEG 2000 のテスト用

*/

#include "Jpeg2KTool.h"


using namespace jbxl;



int main(int argc, char** argv)
{
    DebugMode = ON;

    if (argc<2) exit(1);

    JPEG2KImage jp2 = readJPEG2KFile(argv[1]);

    int ret = 0;
    if (jp2.isNull()) {
        printf("Null\n");
        ret = 1;                // 読み込みに失敗した
    }
    else printf("col = %d, num = %d, mode = %d, spec = %d\n", jp2.col, (int)jp2.image->numcomps, jp2.cmode, jp2.image->color_space);

    printf("state = %d\n", jp2.state);
    jp2.free();
    return ret;
}

