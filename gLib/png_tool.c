/**
@brief    PNG TOOL
@file     png_tool.c
@version  0.9
@date     2024 7/19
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

@param  fname  読み込むファイル名
@return PNGImage データ．state に情報が入る．

@retval JBXL_NORMAL               @b state: 正常終了
@retval JBXL_ERROR                @b state: 初期化エラー
@retval JBXL_GRAPH_OPFILE_ERROR   @b state: ファイルオープンエラー
@retval JBXL_GRAPH_HEADER_ERROR   @b state: 不正ファイル（PNGファイルでない？）
@retval JBXL_GRAPH_IVDCOLOR_ERROR @b state: サポート外のチャンネル（カラー）数
@retval JBXL_GRAPH_MEMORY_ERROR   @b state: メモリエラー
*/
PNGImage  read_png_file(const char* fname)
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
    png_structp reader = png_create_read_struct(PNG_LIBPNG_VER_STRING, NULL, NULL, NULL);
    png_infop info = reader==NULL ? NULL : png_create_info_struct(reader);
    if (info==NULL) {
        if (reader!=NULL) png_destroy_read_struct(&reader, NULL, NULL);
        fclose(fp);
        png.state = JBXL_GRAPH_MEMORY_ERROR;
        return png;
    }
    if (setjmp(png_jmpbuf(reader))) {
        png_destroy_read_struct(&reader, &info, NULL);
        fclose(fp);
        PNGImage error = {0};
        error.state = JBXL_GRAPH_HEADER_ERROR;
        return error;
    }

    png_init_io(reader, fp);
    png_set_sig_bytes(reader, sizeof(sig));
    png_read_png(reader, info, PNG_TRANSFORM_PACKING | PNG_TRANSFORM_STRIP_16, NULL);

    png_uint_32 width = png_get_image_width(reader, info);
    png_uint_32 height = png_get_image_height(reader, info);
    int channels = png_get_channels(reader, info);
    png.type = png_get_color_type(reader, info);
    if (png.type!=PNG_COLOR_TYPE_GRAY && png.type!=PNG_COLOR_TYPE_GA &&
        png.type!=PNG_COLOR_TYPE_RGB && png.type!=PNG_COLOR_TYPE_RGBA) {
        png.state = JBXL_GRAPH_IVDCOLOR_ERROR;
    }
    else if (width>0 && height>0 && channels>0 && width<=(png_uint_32)(INT_MAX/channels) &&
             height<=(png_uint_32)INT_MAX/(width*channels) &&
             png_get_rowbytes(reader, info)==(size_t)width*channels) {
        size_t row = (size_t)width*channels;
        png_bytepp rows = png_get_rows(reader, info);
        png.gp = malloc(row*height);
        if (png.gp!=NULL) {
            for (png_uint_32 y=0; y<height; y++) memcpy(png.gp+y*row, rows[y], row);
            png.xs = (int)width;
            png.ys = (int)height;
            png.col = channels;
            png.state = JBXL_NORMAL;
        }
        else png.state = JBXL_GRAPH_MEMORY_ERROR;
    }
    png_destroy_read_struct(&reader, &info, NULL);
    fclose(fp);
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

