/**
@brief    PNG TOOL
@file     png_tool.c
@version  0.9
@date     2024/07/19
@author   Fumi.Iseki (C)

@attention
*/

#include <limits.h>
#include "png_tool.h"
#include "jbxl_state.h"


#ifdef  ENABLE_PNG


/**
PNGImage  read_png_file(const char* fname)

PNGファイルを読み込んで，PNGImage構造体へデータを格納する．
read_png_file_limit(fname, NULL) と同じ（libpng の既定の制限だけを使う）．

@param  fname  読み込むファイル名
@return PNGImage データ．state に情報が入る．

@retval JBXL_NORMAL               @b state: 正常終了
@retval JBXL_GRAPH_OPFILE_ERROR   @b state: ファイルオープンエラー
@retval JBXL_GRAPH_HEADER_ERROR   @b state: 不正ファイル（PNGファイルでない？，壊れたファイル，大きさが不正）
@retval JBXL_GRAPH_IVDCOLOR_ERROR @b state: サポート外のチャンネル（カラー）数
@retval JBXL_GRAPH_MEMORY_ERROR   @b state: メモリエラー（libpng の初期化のエラーを含む）
*/
PNGImage  read_png_file(const char* fname)
{
    return read_png_file_limit(fname, NULL);
}


/**
PNGImage  read_png_file_limit(const char* fname, const PNGCheckLimit* lim)

PNGファイルを資源の制限 lim 付きで読み込んで，PNGImage構造体へデータを格納する．
読み込みの本体は read_png_fp_limit()（image_check.c）．画像の大きさを検査してから画像の領域を確保する．
信頼できない PNG ファイルを読む場合は lim を指定すること（png_init_check_limit() で既定値を設定してから変更する）．

@param  fname  読み込むファイル名
@param  lim    制限値（幅・高さ，画像データの大きさ，libpng の確保の合計，補助チャンク）．NULL の場合は libpng の既定の制限だけ．
@return PNGImage データ．state に情報が入る．

@retval JBXL_NORMAL               @b state: 正常終了
@retval JBXL_GRAPH_OPFILE_ERROR   @b state: ファイルオープンエラー
@retval JBXL_GRAPH_HEADER_ERROR   @b state: 不正ファイル（PNGファイルでない？，壊れたファイル，大きさが不正）
@retval JBXL_GRAPH_IVDCOLOR_ERROR @b state: サポート外のチャンネル（カラー）数
@retval JBXL_GRAPH_IVDDATA_ERROR  @b state: lim の大きさの制限を超える
@retval JBXL_GRAPH_MEMORY_ERROR   @b state: メモリエラー（libpng の初期化のエラー，lim->max_alloc を超える場合を含む）
*/
PNGImage  read_png_file_limit(const char* fname, const PNGCheckLimit* lim)
{
    PNGImage png = {0};
    png.state = JBXL_GRAPH_OPFILE_ERROR;
    if (fname==NULL) return png;
    FILE* fp = fopen(fname, "rb");
    if (fp==NULL) return png;

    unsigned char sig[PNG_SIGNATURE_SIZE];
    png.state = JBXL_GRAPH_HEADER_ERROR;
    if (fread(sig, 1, sizeof(sig), fp)!=sizeof(sig) || png_sig_cmp(sig, 0, sizeof(sig))) {
        fclose(fp);
        return png;
    }

    PNGReadImage img;
    int ret = read_png_fp_limit(fp, (int)sizeof(sig), lim, &img);
    fclose(fp);

    png.type = (uByte)img.type;
    if (ret==JBXL_NORMAL) {
        png.xs  = img.xs;
        png.ys  = img.ys;
        png.col = img.col;
        png.gp  = img.gp;
        png.state = JBXL_NORMAL;
    }
    else if (ret==JBXL_FILE_READ_ERROR) png.state = JBXL_GRAPH_HEADER_ERROR;    // libpng のエラー（従来と同じ）
    else if (ret==JBXL_ERROR)           png.state = JBXL_GRAPH_MEMORY_ERROR;    // libpng の初期化のエラー（従来と同じ）
    else                                png.state = ret;
    return png;
}


/**
int  write_png_file(const char* fname, PNGImage* png)

png の画像データを fnameに書き出す．

@param  fname  ファイル名
@param  png    保存する PNGデータへのポインタ  

@retval 0                          正常終了
@retval JBXL_GRAPH_OPFILE_ERROR    ファイルオープンエラー
@retval JBXL_GRAPH_HEADER_ERROR    不正ファイル（PNGファイルでない？）
@retval JBXL_GRAPH_MEMORY_ERROR    メモリエラー
@retval JBXL_GRAPH_NODATA_ERROR    png にデータが無い
@retval JBXL_GRAPH_IVDARG_ERROR    ファイル名が NULL
@retval JBXL_GRAPH_IVDCOLOR_ERROR  サポート外のチャンネル（カラー）数
*/
int  write_png_file(const char* fname, PNGImage* png)
{
    if (fname==NULL || png==NULL) return JBXL_GRAPH_IVDARG_ERROR;
    if (png->state!=JBXL_NORMAL || png->gp==NULL) return JBXL_GRAPH_NODATA_ERROR;
    if (png->col<1 || png->col>4) return JBXL_GRAPH_IVDCOLOR_ERROR;
    if (png->xs<=0 || png->ys<=0 || png->xs>INT_MAX/png->col ||
        png->ys>INT_MAX/(png->xs*png->col)) return JBXL_GRAPH_IVDARG_ERROR;

    FILE* fp = fopen(fname, "wb");
    if (fp==NULL) return JBXL_GRAPH_OPFILE_ERROR;

    png_structp writer = png_create_write_struct(PNG_LIBPNG_VER_STRING, NULL, NULL, NULL);
    png_infop info = writer==NULL ? NULL : png_create_info_struct(writer);
    if (info==NULL) {
        if (writer!=NULL) png_destroy_write_struct(&writer, NULL);
        fclose(fp);
        return JBXL_GRAPH_MEMORY_ERROR;
    }
    if (setjmp(png_jmpbuf(writer))) {
        png_destroy_write_struct(&writer, &info);
        fclose(fp);
        return JBXL_GRAPH_ERROR;
    }

    const int types[] = {PNG_COLOR_TYPE_GRAY, PNG_COLOR_TYPE_GA, PNG_COLOR_TYPE_RGB, PNG_COLOR_TYPE_RGBA};
    png->type = types[png->col-1];
    png_init_io(writer, fp);
    png_set_IHDR(writer, info, png->xs, png->ys, 8, png->type, PNG_INTERLACE_NONE,
                 PNG_COMPRESSION_TYPE_DEFAULT, PNG_FILTER_TYPE_DEFAULT);
    png_write_info(writer, info);
    size_t row = (size_t)png->xs*png->col;
    for (int y=0; y<png->ys; y++) png_write_row(writer, png->gp+y*row);
    png_write_end(writer, info);
    png_destroy_write_struct(&writer, &info);
    return fclose(fp)==0 ? 0 : JBXL_GRAPH_ERROR;
}


/**
WSGraph  PNGImage2WSGraph(PNGImage png)

PNGデータをチャンネル分解して，WSGraphに格納する．
*/
WSGraph  PNGImage2WSGraph(PNGImage png)
{
    WSGraph vp = make_WSGraph(png.xs, png.ys, png.col);
    if (vp.state!=JBXL_NORMAL || vp.gp==NULL) return vp;

    int i, j, k;
    for (k=0; k<png.col; k++) {
        int kp = k*png.xs*png.ys;
        for (j=0; j<png.ys;  j++) {
            int jp = j*png.xs;
            int ip = jp + kp;
            int cp = jp*png.col + k;
            for (i=0; i<png.xs;  i++) {
                //vp.gp[k*png.xs*png.ys + j*png.xs + i] = png.gp[png.col(j*png.xs + i) + k];
                vp.gp[ip + i] = (sWord)png.gp[cp + png.col*i];
            }
        }
    }
    return vp;
}


/**
BSGraph  PNGImage2BSGraph(PNGImage png)

PNGデータをチャンネル分解して，BSGraphに格納する．
*/
BSGraph  PNGImage2BSGraph(PNGImage png)
{
    BSGraph vp = make_BSGraph(png.xs, png.ys, png.col);
    if (vp.state!=JBXL_NORMAL || vp.gp==NULL) return vp;

    int i, j, k;
    for (k=0; k<png.col; k++) {
        int kp = k*png.xs*png.ys;
        for (j=0; j<png.ys;  j++) {
            int jp = j*png.xs;
            int ip = jp + kp;
            int cp = jp*png.col + k;
            for (i=0; i<png.xs;  i++) {
                vp.gp[ip + i] = (uByte)png.gp[cp + png.col*i];
            }
        }
    }
    return vp;
}


/**
PNGImage  WSGraph2PNGImage(WSGraph vp)
*/
PNGImage  WSGraph2PNGImage(WSGraph vp)
{
    PNGImage png;
    memset(&png, 0, sizeof(PNGImage));

    png.xs  = vp.xs;
    png.ys  = vp.ys;
    png.col = vp.zs;
    int length = png.xs*png.ys*png.col;
    
    if      (vp.zs==1) png.type = PNG_COLOR_TYPE_GRAY;
    else if (vp.zs==2) png.type = PNG_COLOR_TYPE_GA;
    else if (vp.zs==3) png.type = PNG_COLOR_TYPE_RGB;
    else if (vp.zs==4) png.type = PNG_COLOR_TYPE_RGBA;
    else {
        memset(&png, 0, sizeof(PNGImage));
        png.state = JBXL_GRAPH_IVDCOLOR_ERROR;
        return png;
    }
    png.gp = (uByte*)malloc(sizeof(uByte)*length);
    if (png.gp==NULL) {
        memset(&png, 0, sizeof(PNGImage));
        png.state = JBXL_GRAPH_MEMORY_ERROR;
        return png;
    }
        
    int i, j, k;
    for (k=0; k<png.col; k++) {
        int kp = k*png.xs*png.ys;
        for (j=0; j<png.ys;  j++) {
            int jp = j*png.xs;
            int ip = jp + kp;
            int cp = jp*png.col + k;
            for (i=0; i<png.xs;  i++) {
                png.gp[cp + png.col*i] = (uByte)vp.gp[ip + i];
            }
        }
    }
    png.state = JBXL_NORMAL;
    return png;
}


/**
PNGImage  BSGraph2PNGImage(BSGraph vp)
*/
PNGImage  BSGraph2PNGImage(BSGraph vp)
{
    PNGImage png;
    memset(&png, 0, sizeof(PNGImage));

    png.xs  = vp.xs;
    png.ys  = vp.ys;
    png.col = vp.zs;
    int length = png.xs*png.ys*png.col;
    
    if      (vp.zs==1) png.type = PNG_COLOR_TYPE_GRAY;
    else if (vp.zs==2) png.type = PNG_COLOR_TYPE_GA;
    else if (vp.zs==3) png.type = PNG_COLOR_TYPE_RGB;
    else if (vp.zs==4) png.type = PNG_COLOR_TYPE_RGBA;
    else {
        memset(&png, 0, sizeof(PNGImage));
        png.state = JBXL_GRAPH_IVDCOLOR_ERROR;
        return png;
    }

    png.gp = (uByte*)malloc(sizeof(uByte)*length);
    if (png.gp==NULL) {
        memset(&png, 0, sizeof(PNGImage));
        png.state = JBXL_GRAPH_MEMORY_ERROR;
        return png;
    }
        
    int i, j, k;
    for (k=0; k<png.col; k++) {
        int kp = k*png.xs*png.ys;
        for (j=0; j<png.ys;  j++) {
            int jp = j*png.xs;
            int ip = jp + kp;
            int cp = jp*png.col + k;
            for (i=0; i<png.xs;  i++) {
                png.gp[cp + png.col*i] = vp.gp[ip + i];
            }
        }
    }
    png.state = JBXL_NORMAL;
    return png;
}


/**
void  free_PNGImage(PNGImage* png)
*/
void  free_PNGImage(PNGImage* png)
{
    if (png==NULL) return;
    if (png->gp!=NULL) free(png->gp);
    memset(png, 0, sizeof(PNGImage));

    return;
}



#endif  // DISABLE_PNG

