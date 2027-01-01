/**
@brief    TGA 画像の読み込みと書き出し (ファイル，メモリ)
@file     TgaTool.cpp
@version  0.9
@date     2015/05/09
@author   Fumi.Iseki (C)

読み込みは，フルカラーとグレースケールの，無圧縮と RLE 圧縮 (画像タイプ 2, 3, 10, 11) に対応する．カラーマップ形式には対応しない．
*/

#include "TgaTool.h"


using namespace jbxl;


/**
void  TGAImage::init(void) 

メンバ変数を初期化する．
*/
void  TGAImage::init(void) 
{ 
    xs      = 0;
    ys      = 0;
    col     = 0; 
    length  = 0;
    state   = 0;
    gp      = NULL;

    memset(hd, 0, TGA_HEADER_SIZE);
    memset(ft, 0, TGA_FOOTER_SIZE);

    int len = (int)strlen(TGA_FOOTER_STR) + 1;
    int pos = TGA_FOOTER_SIZE - len;
    memcpy(ft + pos, TGA_FOOTER_STR, len);

    return;
}


/**
bool  TGAImage::isNull(void) 

グラフィックデータを持いないか？

@retval true   持っていない
@retval false  持っている
*/
bool  TGAImage::isNull(void) 
{   
    if (gp==NULL) return true; 
    return false;
}


/**
void  TGAImage::clear(void) 

全データを 0 にする．
*/
void  TGAImage::clear(void) 
{
    if (gp!=NULL && length>0) memset(gp, 0, length);
    return;
}


/**
void  TGAImage::fill(uByte v) 

全データを v にする．RLE 圧縮済みのデータには使用しないこと．

@param  v  設定する値
*/
void  TGAImage::fill(uByte v) 
{
    if (gp!=NULL && length>0) memset(gp, v, length);
    return;
}


/**
void  TGAImage::free(void) 

グラフィックデータを開放する
*/
void  TGAImage::free(void) 
{  
    if (gp!=NULL) ::free(gp); 
    init();

    return;
}


/**
void   TGAImage::setzero(int x, int y, int c) 

x*y*c のグラフィックデータ領域を確保し，0 にする．失敗した場合は gp が NULL になる．

@param  x  横の画素数
@param  y  縦の画素数
@param  c  1画素のバイト数（成分の数）
*/
void   TGAImage::setzero(int x, int y, int c) 
{ 
    getm(x, y, c); 
    if (gp==NULL) return;

    xs  = x;
    ys  = y;
    col = c;
    length = x*y*c;
    state = 0;

    return;
}


/**
void   TGAImage::getm(int x, int y, int c)

x*y*c のグラフィックデータ領域を確保し，0 にする．@n
既に持っているグラフィックデータは解放しない (浅いコピーで共有している場合があるため)．必要なら先に free() を呼ぶこと．@n
大きさが不正な場合やメモリを確保できない場合は，gp が NULL になり state にエラーが入る．

@param  x  横の画素数
@param  y  縦の画素数
@param  c  1画素のバイト数（成分の数）
*/
void   TGAImage::getm(int x, int y, int c)
{
    gp = NULL;
    length = 0;

    if (x<=0 || y<=0 || c<=0 || x>INT_MAX/y || x*y>INT_MAX/c) {
        state = JBXL_GRAPH_IVDARG_ERROR;
        return;
    }
    gp = (uByte*)malloc((size_t)x*y*c);
    if (gp==NULL) {
        state = JBXL_GRAPH_MEMORY_ERROR;
        return;
    }
    memset(gp, 0, (size_t)x*y*c);

    return;
}



/////////////////////////////////////////////////////////////////////////////////////////

/**
TGAImage  jbxl::readTGAFile(const char* fname)

TGAファイルを読み込んで，TGAImage構造体へデータを格納する．

@param  fname  読み込むファイル名

@return TGAImage データ．gp==NULL の場合，@b state に情報が入る．
@retval JBXL_GRAPH_IVDARG_ERROR @b state: ファイル名が NULL
@retval JBXL_GRAPH_OPFILE_ERROR @b state: ファイルオープンエラー
@retval その他                  @b state: readTGAData() のエラー
*/
TGAImage  jbxl::readTGAFile(const char* fname)
{
    TGAImage tga;
    FILE*  fp;

    if (fname==NULL) {
        tga.state = JBXL_GRAPH_IVDARG_ERROR;
        return tga;
    }

    fp = fopen(fname, "rb");
    if (fp==NULL) {
        tga.gp   = NULL;
        tga.state = JBXL_GRAPH_OPFILE_ERROR;
        return tga;
    }

    tga = readTGAData(fp);
    fclose(fp);

    return tga;
}


/// エラーの場合は画像データを解放して，state にエラーコードを入れる．
static TGAImage  _tga_read_error(TGAImage tga, int err)
{
    tga.free();
    tga.state = err;
    return tga;
}


/**
TGAImage  jbxl::readTGAData(FILE* fp)

TGAファイルを読み込んで，TGAImage構造体へデータを格納する．
読み込んだデータは非圧縮状態．@n
フッタ（TGA 2.0）が無いファイルも読み込める．その場合 ft は既定のフッタになる．

@param  fp  読み込むファイルの記述子

@return TGAImage データ．gp==NULL の場合，@b state に情報が入る．
@retval JBXL_GRAPH_OPFILE_ERROR  @b state: ファイル記述子が NULL
@retval JBXL_FILE_READ_ERROR     @b state: 読み込みエラー（ファイルが短い）
@retval JBXL_GRAPH_HEADER_ERROR  @b state: 不正なヘッダ（画像の大きさ，色深度）
@retval JBXL_GRAPH_MEMORY_ERROR  @b state: メモリエラー
@retval JBXL_GRAPH_IVDFMT_ERROR  @b state: サポート外のデータ形式
@retval JBXL_GRAPH_IVDDATA_ERROR @b state: RLE データが画像の大きさを越える
*/
TGAImage  jbxl::readTGAData(FILE* fp)
{
    TGAImage tga;
    int rle = FALSE;

    if (fp==NULL) {
        tga.state = JBXL_GRAPH_OPFILE_ERROR;
        return tga;
    }
    if (fseek(fp, 0, SEEK_SET)!=0) return _tga_read_error(tga, JBXL_FILE_READ_ERROR);

    size_t ret = fread(&tga.hd, TGA_HEADER_SIZE, 1, fp);
    if (ret!=1) {
        DEBUG_MODE PRINT_MESG("JBXL::readTGAData: ERROR: File read Error\n");
        return _tga_read_error(tga, JBXL_FILE_READ_ERROR);
    }

    int kind = (int)tga.hd[2];
    if (kind == 2) {
        tga.col = 3;
    }
    else if (kind == 3) {
        tga.col = 1;
    }
    else if (kind == 10) {
        tga.col = 3;
        rle = TRUE;
    }
    else if (kind == 11) {
        tga.col = 1;
        rle = TRUE;
    }
    else {
        DEBUG_MODE PRINT_MESG("JBXL::readTGAData: ERROR: no supported File Format (%d)\n", kind);
        return _tga_read_error(tga, JBXL_GRAPH_IVDFMT_ERROR);
    }    

    // TGA の数値はホストに依らずリトルエンディアン
    tga.xs = tga.hd[12] + tga.hd[13]*256;
    tga.ys = tga.hd[14] + tga.hd[15]*256;

    uByte alpha = tga.hd[17] & 0x0f;        // αチャンネル
    if (alpha != 0x08 && alpha != 0x00) {
        DEBUG_MODE PRINT_MESG("JBXL::readTGAData: ERROR: unkonwn Alpha Channel (0x%02x)\n", alpha);
        return _tga_read_error(tga, JBXL_GRAPH_IVDFMT_ERROR);
    }
    else if (alpha == 0x08) {
        tga.col++;
    }
    if (tga.col*8 != (int)tga.hd[16]) {
        if (tga.hd[16]%8!=0 || tga.hd[16]<8 || tga.hd[16]>32) {
            DEBUG_MODE PRINT_MESG("JBXL::readTGAData: ERROR: unsupported depth (%d)\n", (int)tga.hd[16]);
            return _tga_read_error(tga, JBXL_GRAPH_HEADER_ERROR);
        }
        tga.col = (int)tga.hd[16]/8;
        PRINT_MESG("JBXL::readTGAData: Warning: Not Match Color Num! set color num = %d\n", tga.col);
    }
    if (tga.xs<=0 || tga.ys<=0) {
        return _tga_read_error(tga, JBXL_GRAPH_HEADER_ERROR);
    }
    PRINT_MESG("JBXL::readTGAData: TGA File (%d, %d, %d)\n", tga.xs, tga.ys, tga.col);

    int datasize = tga.xs*tga.ys*tga.col;   // 最大 65535*65535*4 なので，int を越えないか確認する
    if ((long long)tga.xs*tga.ys*tga.col>INT_MAX) {
        return _tga_read_error(tga, JBXL_GRAPH_HEADER_ERROR);
    }
    tga.length = datasize;

    tga.gp = (uByte*)malloc(datasize);
    if (tga.gp==NULL) {
        PRINT_MESG("JBXL::readTGAData: ERROR: out of Memory!\n");
        return _tga_read_error(tga, JBXL_GRAPH_MEMORY_ERROR);
    }
    memset(tga.gp, 0, datasize);

    // 画像 ID とカラーマップを読み飛ばす
    long skip = (long)tga.hd[0];
    if (tga.hd[1]!=0) {
        long cmap_len = (long)tga.hd[5] + (long)tga.hd[6]*256;
        skip += cmap_len*(((long)tga.hd[7]+7)/8);
    }
    if (skip>0 && fseek(fp, skip, SEEK_CUR)!=0) {
        return _tga_read_error(tga, JBXL_FILE_READ_ERROR);
    }

    if (rle) {
        // RLE
        int   size = 0;
        uByte chunk;
        uByte buf[4];

        while (size<datasize) {
            ret = fread(&chunk, 1, 1, fp);
            if (ret!=1) {
                DEBUG_MODE PRINT_MESG("JBXL::readTGAData: ERROR: File read Error\n");
                return _tga_read_error(tga, JBXL_FILE_READ_ERROR);
            }
            int rep = (int)(chunk & 0x7f) + 1;
            if (rep*tga.col > datasize-size) {
                DEBUG_MODE PRINT_MESG("JBXL::readTGAData: ERROR: RLE data exceeds the image size.\n");
                return _tga_read_error(tga, JBXL_GRAPH_IVDDATA_ERROR);
            }
            if (chunk & 0x80) {
                ret = fread(buf, tga.col, 1, fp);
                if (ret!=1) {
                    return _tga_read_error(tga, JBXL_FILE_READ_ERROR);
                }
                for (int j=0; j<rep; j++) {
                    for (int i=0; i<tga.col; i++) tga.gp[size++] = buf[i];
                }
            }
            else {
                ret = fread(tga.gp + size, tga.col*rep, 1, fp);
                if (ret!=1) {
                    return _tga_read_error(tga, JBXL_FILE_READ_ERROR);
                }
                size += tga.col*rep;
            }
        }
        tga.hd[2] &= ~0x08; //  非圧縮状態
    }
    else {
        ret = fread(tga.gp, datasize, 1, fp);
        if (ret!=1) {
            return _tga_read_error(tga, JBXL_FILE_READ_ERROR);
        }
    }

    // フッタ (TGA 2.0) は，ファイルの最後にある場合だけ使う．
    uByte ft[TGA_FOOTER_SIZE];
    int   len = (int)strlen(TGA_FOOTER_STR) + 1;
    if (fseek(fp, -TGA_FOOTER_SIZE, SEEK_END)==0 && fread(ft, TGA_FOOTER_SIZE, 1, fp)==1 &&
        !memcmp(ft + TGA_FOOTER_SIZE - len, TGA_FOOTER_STR, len)) {
        memcpy(tga.ft, ft, TGA_FOOTER_SIZE);
    }

    tga.state = 0;
    return tga;
}


/**
int  jbxl::writeTGAFile(const char* fname, TGAImage* tga)

tga の画像データを fnameに書き出す．

@param  fname  ファイル名
@param  tga    保存する TGAデータ

@retval 0                          正常終了
@retval JBXL_GRAPH_OPFILE_ERROR    ファイルオープンエラー
@retval JBXL_GRAPH_NODATA_ERROR    tga にデータが無い
@retval JBXL_GRAPH_IVDARG_ERROR    ファイル名が NULL
@retval JBXL_GRAPH_IVDCOLOR_ERROR  サポート外のチャンネル数
@retval JBXL_FILE_WRITE_ERROR      書き込みエラー
*/
int  jbxl::writeTGAFile(const char* fname, TGAImage* tga)
{
    FILE*  fp;
    int    ret;

    if (fname==NULL || tga==NULL) return JBXL_GRAPH_IVDARG_ERROR;
    if (tga->col<=0 || tga->col>4) return JBXL_GRAPH_IVDCOLOR_ERROR;
    if (tga->gp==NULL || tga->length<=0) return JBXL_GRAPH_NODATA_ERROR;

    fp = fopen(fname, "wb");
    if (fp==NULL) {
        return JBXL_GRAPH_OPFILE_ERROR;
    }

    ret = writeTGAData(fp, tga);
    if (fclose(fp)!=0 && ret==0) ret = JBXL_FILE_WRITE_ERROR;

    return ret;
}


/**
int  jbxl::writeTGAData(FILE* fp, TGAImage* tga)

tga の画像データを fpに書き出す．

@param  fp     ファイル記述子
@param  tga    保存する TGAデータ

@retval 0                          正常終了
@retval JBXL_GRAPH_OPFILE_ERROR    ファイルオープンエラー
@retval JBXL_GRAPH_NODATA_ERROR    tga にデータが無い
@retval JBXL_GRAPH_IVDARG_ERROR    tga が NULL
@retval JBXL_GRAPH_IVDCOLOR_ERROR  サポート外のチャンネル数
@retval JBXL_FILE_WRITE_ERROR      書き込みエラー
*/
int  jbxl::writeTGAData(FILE* fp, TGAImage* tga)
{
    if (fp==NULL) return JBXL_GRAPH_OPFILE_ERROR;
    if (tga==NULL) return JBXL_GRAPH_IVDARG_ERROR;
    if (tga->col<=0 || tga->col>4) return JBXL_GRAPH_IVDCOLOR_ERROR;
    if (tga->gp==NULL || tga->length<=0) return JBXL_GRAPH_NODATA_ERROR;

    if (fwrite(tga->hd, TGA_HEADER_SIZE, 1, fp)!=1) return JBXL_FILE_WRITE_ERROR;
    if (fwrite(tga->gp, tga->length, 1, fp)!=1)     return JBXL_FILE_WRITE_ERROR;
    if (fwrite(tga->ft, TGA_FOOTER_SIZE, 1, fp)!=1) return JBXL_FILE_WRITE_ERROR;

    return 0;
}


/**
int  jbxl::setupTGAData(TGAImage* tga, bool rle)

TGAのヘッダを設定し直して，必要なら RLEを行う．@n
RLE は 1行ごとに行い，圧縮後のサイズが元の 80%未満になる場合だけ，gp を圧縮データに置き換える．@n
既に RLE 圧縮したデータには使用できない．

@param  tga    TGAデータへのポインタ
@param  rle    RLE（連長圧縮）を行うかどうか

@retval 0      正常終了
@retval <0     エラーコード
*/
int  jbxl::setupTGAData(TGAImage* tga, bool rle)
{
    if (tga==NULL) return JBXL_GRAPH_IVDARG_ERROR;
    if (tga->col<=0 || tga->col>4) return JBXL_GRAPH_IVDCOLOR_ERROR;
    if (tga->xs<=0 || tga->ys<=0 || tga->xs>65535 || tga->ys>65535) return JBXL_GRAPH_IVDARG_ERROR;
    if ((long long)tga->xs*tga->ys*tga->col>INT_MAX) return JBXL_GRAPH_IVDARG_ERROR;
    if (tga->gp!=NULL && (tga->hd[2] & 0x08)) return JBXL_GRAPH_IVDARG_ERROR;     // RLE 圧縮済み

    memset(tga->hd, 0, TGA_HEADER_SIZE);
    if      (tga->col==3 || tga->col==4) tga->hd[2] = 2;    // Full Color
    else if (tga->col==1 || tga->col==2) tga->hd[2] = 3;    // Gray Scale
    else return JBXL_GRAPH_IVDFMT_ERROR;

    // TGA の数値はホストに依らずリトルエンディアン
    tga->hd[12] = (uByte)(tga->xs%256);
    tga->hd[13] = (uByte)(tga->xs/256);
    tga->hd[14] = (uByte)(tga->ys%256);
    tga->hd[15] = (uByte)(tga->ys/256);

    tga->hd[16] = tga->col*8;                   // depth
    tga->hd[17] = 0x20;                         // 0x20: Y方向:Top->Down
    tga->hd[10] = tga->hd[14];                  // Y posion for 0x20
    tga->hd[11] = tga->hd[15];                  // 
    if (tga->col==2 || tga->col==4) {
        tga->hd[17] |= 0x08;                    // 0x08: αチャンネル深度
    }
    tga->length = tga->xs*tga->ys*tga->col;     // データ（gp）長

    if (rle && tga->gp!=NULL) {
        int    col = tga->col;
        int    xs  = tga->xs;
        size_t row_max = (size_t)xs*col + (size_t)(xs+127)/128;   // 1行の最大の圧縮後サイズ
        size_t buf_len = row_max*tga->ys;
        uByte* buf = (uByte*)malloc(buf_len);
        if (buf==NULL) return JBXL_GRAPH_MEMORY_ERROR;

        size_t j = 0;
        for (int y=0; y<tga->ys; y++) {
            uByte* row = tga->gp + (size_t)y*xs*col;
            int x = 0;
            while (x<xs) {
                int run = 1;
                while (x+run<xs && run<128 && !memcmp(row+x*col, row+(x+run)*col, col)) run++;
                if (run>=2) {                   // 同じ画素の繰り返し
                    buf[j++] = (uByte)(0x80 + run - 1);
                    memcpy(buf+j, row+x*col, col);
                    j += col;
                    x += run;
                }
                else {                          // 繰り返しの無い画素の並び
                    int start = x;
                    int cnt   = 0;
                    while (x<xs && cnt<128) {
                        if (x+1<xs && !memcmp(row+x*col, row+(x+1)*col, col)) break;
                        x++;
                        cnt++;
                    }
                    buf[j++] = (uByte)(cnt - 1);
                    memcpy(buf+j, row+start*col, (size_t)cnt*col);
                    j += (size_t)cnt*col;
                }
            }
        }

        if ((double)j < tga->length*0.8) {
            DEBUG_MODE PRINT_MESG("JBXL::setupTGAData: exec RLE (%d -> %d)\n", tga->length, (int)j);
            tga->hd[2] |= 0x08;
            tga->length = (int)j;
            ::free(tga->gp);
            tga->gp = buf;
        }
        else {
            ::free(buf);
        }
    }
    return 0;
}
