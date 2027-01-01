/**
@brief    JPEG 2000 のデータの先頭部分の判定と，壊れたファイルの修復（OpenJPEG 1.5 用と 2.x 用で共通の関数）
@file

Jpeg20000 の v1, v2 の共通ライブラリ

注意：
このファイルは Jpeg2KTool.cpp および Jpeg2KTool2.cpp　から include される．
従って，このファイルを単体でコンパイルする必要は無い．
*/


/**
JPEG 2000のヘッダからファイルの種類を返す．@n
ただし，ヘッダから JP2K_FMT_JPTであることは判別できないので，注意する．

@param buf ヘッダ情報の入った Buffer変数．最低12Byte必要．
@return    ファイル種別 (JP2K_FMT_NONE, JP2K_FMT_JP2, JP2K_FMT_J2K)
*/
int  jbxl::isJPEG2KHeader(Buffer buf)
{
    int format = JP2K_FMT_NONE;

    if (!memcmp(buf.buf, JP2K_MAGIC_RFC3745_JP2, 12) || !memcmp(buf.buf, JP2K_MAGIC_JP2, 4)) {
        format = JP2K_FMT_JP2;
    }
    else if (!memcmp(buf.buf, JP2K_MAGIC_J2K, 4)) {
        format = JP2K_FMT_J2K;
    }
    return format;
}


/**
破損した JPEG 2000のファイルを修復して，writef の名前で保存．
とは言っても修復すのは Title Part の Lost と EOC のみ．

@param  fname   修復するファイル名
@param  writef  保存するファイル名
@retval JBXL_NORMAL              修復して保存した
@retval JBXL_GRAPH_IVDARG_ERROR  引数が NULL
@retval JBXL_GRAPH_RDFILE_ERROR  ファイルを読み込めない
@retval JBXL_GRAPH_IVDDATA_ERROR 修復する箇所が見つからない（保存しない）
@retval JBXL_GRAPH_WRFILE_ERROR  書き込みの失敗
*/
int  jbxl::repairJPEG2KFile(const char* fname, const char* writef)
{
    if (fname==NULL || writef==NULL) return JBXL_GRAPH_IVDARG_ERROR;
    int c_flag = FALSE;

    // read file
    Buffer buf = read_Buffer_file(fname);
    if (buf.vldsz<=0) return JBXL_GRAPH_RDFILE_ERROR;

    // EOC (ffd9)
    unsigned char eoc[] = {0xff, 0xd9};
    if (buf.buf[buf.vldsz-2]!=eoc[0] || buf.buf[buf.vldsz-1]!=eoc[1]) {
        cat_b2Buffer(eoc, &buf, 2);
        c_flag = TRUE;
    }

    // Title Part (ff90)
    for (int i=0; i<buf.vldsz-1; i++) {
        if (buf.buf[i]==0xff && buf.buf[i+1]==0x90) {
            if (i+9<buf.vldsz) {
                buf.buf[i+6] = 0x00;                    // Lost: 0 でOK
                buf.buf[i+7] = 0x00;
                buf.buf[i+8] = 0x00;
                buf.buf[i+9] = 0x00;
                c_flag = TRUE;
                break;
            }
        }
    }
 
    // write file
    int ret = JBXL_GRAPH_IVDDATA_ERROR;
    if (c_flag) {
        ret = JBXL_NORMAL;
        int sbf = save_Buffer_file(buf, (char*)writef);
        if (!sbf) ret = JBXL_GRAPH_WRFILE_ERROR;
    }
    free_Buffer(&buf);

    return ret;
}

