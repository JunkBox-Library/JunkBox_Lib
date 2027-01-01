/**
@brief    TIFF ファイルの IFD (タグ) の読み込み，検索，表示と，無圧縮の画像データの取り出し
@file
@version  0.9
@date     2010/11/09
@author   Fumi.Iseki (C)

複数の画像を含むファイルは，IFD の配列として読み込む．画像データはストリップ形式とタイル形式に対応する．
圧縮された画像と，カラーマップを使う画像のデータは取り出せない．書き出しの機能は無い．
*/

#include <limits.h>
#include <stdint.h>
#include "tiff_tool.h"

// C++ (g++) でコンパイルする場合 (C++Lib/GraphLib)．tools.h の freeNull() は C の場合だけ定義される
#ifdef CPLUSPLUS
    #ifndef freeNull
        #define freeNull(p)  {if((p)!=NULL) free(p); (p)=NULL;}
    #endif
#endif


int  TIFF_Swap_Flag = FALSE;


// The public pointer-only helpers require a complete, trusted TIFF buffer.
static TIFF_ifd* read_ifd(unsigned char* buf, size_t length, int num);
static void process_ifd(TIFF_ifd* ptr, unsigned char* buf, size_t length);

static int tiff_range(size_t length, size_t offset, size_t count)
{
    return offset<=length && count<=length-offset;
}


/// ファイルのバイト順 (TRUE: リトルエンディアン) で 16bit, 32bit 値を読む．
static unsigned int tiff_u16(const unsigned char* ptr, int little)
{
    if (little) return (unsigned int)ptr[0] | ((unsigned int)ptr[1]<<8);
    return ((unsigned int)ptr[0]<<8) | (unsigned int)ptr[1];
}


static unsigned int tiff_u32(const unsigned char* ptr, int little)
{
    if (little) return (unsigned int)ptr[0] | ((unsigned int)ptr[1]<<8) | ((unsigned int)ptr[2]<<16) | ((unsigned int)ptr[3]<<24);
    return ((unsigned int)ptr[0]<<24) | ((unsigned int)ptr[1]<<16) | ((unsigned int)ptr[2]<<8) | (unsigned int)ptr[3];
}


/// IFD エントリの値フィールド (4Byte) をホストで扱える形にする．
/// 値が 4Byte に収まる場合，1Byte型はファイル上の並びのまま，2Byte型は 0番目を下位 16bit,
/// 1番目を上位 16bit に入れる．それ以外 (4Byte型の値，オフセット) は 32bit 値．
static uDWord tiff_entry_value(const unsigned char* ptr, int type, uDWord count, int little)
{
    int unit = get_tiff_type_length(type);
    if (unit==1 && count<=4) {
        uDWord value;
        memcpy(&value, ptr, sizeof(value));
        return value;
    }
    if (unit==2 && count<=2) return tiff_u16(ptr, little) | (tiff_u16(ptr+2, little)<<16);
    return tiff_u32(ptr, little);
}


/// 外部に置かれた値の配列を，ファイルのバイト順からホストのバイト順に変換する．
static void tiff_array_to_host(unsigned char* data, int type, size_t size, int little)
{
    size_t unit = get_tiff_type_length(type);
    if (type==TIFF_TYPE_RATIONAL || type==TIFF_TYPE_SRATIONAL) unit = 4;
    if (unit<=1 || little==is_little_endian()) return;
    for (size_t i=0; i+unit<=size; i+=unit) {
        for (size_t j=0; j<unit/2; j++) {
            unsigned char tmp = data[i+j];
            data[i+j] = data[i+unit-1-j];
            data[i+unit-1-j] = tmp;
        }
    }
}


/**
TIFF_ifd**  read_tiff_file(const char* fname)

TIFF形式の画像データを読みこむ．

@param  fname  読み込むファイル名
@return TIFFImage データ
*/
TIFF_ifd**  read_tiff_file(const char* fname)
{
    TIFF_ifd** ptr_ifd = NULL;
    unsigned long int size;
    int  i;

    ptr_ifd = (TIFF_ifd**)malloc((MAX_IFD_DEM_NUM+1)*sizeof(TIFF_ifd*));
    if (ptr_ifd==NULL) return NULL;
    for (i=0; i<MAX_IFD_DEM_NUM+1; i++) ptr_ifd[i] = NULL;
        
    unsigned char* buf = read_file(fname, &size);
    if (size<=0 || buf==NULL) {
        free(ptr_ifd);
        freeNull(buf);
        return NULL;
    }

    int num = 0;
    do {
        ptr_ifd[num] = read_ifd(buf, size, num+1);
        if (ptr_ifd[num]==NULL) break;
        num++;
    } while(num<MAX_IFD_DEM_NUM && ptr_ifd[num-1]->value!=0);

    //if (num==MAX_IFD_DEM_NUM && ptr_ifd[num-1]->value!=0) {
    //  PRINT_MESG("READ_TIFF_FILE: included image file number is over %d!!\n", MAX_IFD_DEM_NUM);
    //}

    if (num==0) {
        free(ptr_ifd);
        free(buf);
        return NULL;
    }
    for (i=0; i<num; i++) {
        process_ifd(ptr_ifd[i], buf, size);
    }

    freeNull(buf);
    return ptr_ifd;
}


/**
TIFF_ifd*  get_tiff_ifd(unsigned char* buf, int num)

TIFF形式のデータから num番目の IFDデータを取り出す．

@param  buf  TIFFデータの格納された Buffer型変数
@param  num  何番目の IFDデータを取り出すか？

@return IFDデータ (ifd)
@retval ifd->tag==0 is header
@retval ifd->type  is seq number of this image (num)
@retval ifd->count is number of IFDs in this image
@retval ifd->value is next image IFD offset. if this is 0, next image does not exist

各エントリの tag, type, count はホストのバイト順に変換される．value は値が 4Byte に収まる場合，
1Byte型はファイル上の並び，2Byte型は 0番目が下位 16bit，1番目が上位 16bit，それ以外は 32bit 値になる．
値の取り出しには get_tiff_uint_field() などを使う (TIFF_Swap_Flag には依存しない)．

@attention buf は完全で信頼できる TIFF データでなければならない (範囲の確認は行わない)．
           ファイルから読む場合は read_tiff_file() を使う．
*/
TIFF_ifd*  get_tiff_ifd(unsigned char* buf, int num)
{
    return read_ifd(buf, SIZE_MAX, num);
}


static TIFF_ifd* read_ifd(unsigned char* buf, size_t length, int num)
{
    TIFF_ifd* ifd = NULL;
    int  i, k, little;

    if (buf==NULL || length<8 || num==0) return NULL;

    // Endian
    if      (buf[0]=='I' && buf[1]=='I') little = TRUE;
    else if (buf[0]=='M' && buf[1]=='M') little = FALSE;
    else return NULL;
    TIFF_Swap_Flag = little!=is_little_endian();    // 互換性のために設定する．取得関数は参照しない．

    if (tiff_u16(buf+2, little)!=42) return NULL;   // version
    unsigned int offset = tiff_u32(buf+4, little);
    if (num<0) num = 1;

    k = 0;
    while (k!=num && offset!=0) {
        k++;
        if (!tiff_range(length, offset, 2)) return NULL;
        unsigned char* ptr = buf + offset;
        unsigned short nn = (unsigned short)tiff_u16(ptr, little);
        if (!tiff_range(length, offset, 2+(size_t)nn*12+4)) return NULL;
        ptr += 2;

        if (k==num) {
            ifd = (TIFF_ifd*)malloc(sizeof(TIFF_ifd)*(nn+1));
            if (ifd==NULL) {
                return NULL;
            }
            memset(ifd, 0, sizeof(TIFF_ifd)*(nn+1));
            ifd[0].type  = num;
            ifd[0].count = nn;
            for (i=1; i<=nn; i++) {
                ifd[i].tag   = (uWord)tiff_u16(ptr, little);
                ifd[i].type  = (sWord)tiff_u16(ptr+2, little);
                ifd[i].count = tiff_u32(ptr+4, little);
                ifd[i].value = tiff_entry_value(ptr+8, ifd[i].type, ifd[i].count, little);
                ifd[i].ex_value = NULL;
                ptr += 12;
            }
        }
        else {
            ptr += (size_t)nn*12;
        }

        offset = tiff_u32(ptr, little);
    }

    if (ifd!=NULL) ifd[0].value = offset;
    return ifd;
}


/**
TIFF の IFD（エントリの配列）ptr を，ファイルの内容 buf を参照して処理する．buf の長さを検査できないので，信頼できないデータには使わないこと．

@param[in,out] ptr  処理する IFD の配列
@param         buf  TIFF ファイル全体の内容
*/
void  proc_tiff_ifd(TIFF_ifd* ptr, unsigned char* buf)
{
    process_ifd(ptr, buf, SIZE_MAX);
}


static void process_ifd(TIFF_ifd* ptr, unsigned char* buf, size_t length)
{
    if (ptr==NULL || buf==NULL) return;
    int i, j;
    int little = buf[0]=='I';
    int cnt = ptr->count;
    int width=0, height=0, depth=1, bdepth=1, comp=1, color=0;
    int tilew=0, tileh=0;

    MSGraph vp;
    TIFF_ifd* ifd = ptr + 1;
    TIFF_ifd* strip_ifd = NULL;
    size_t capacity = 0;

    memset(&vp, 0, sizeof(MSGraph));

    for (i=1; i<=cnt; i++) {

        size_t unit = get_tiff_type_length(ifd->type);
        if (unit==0) {
            ifd++;
            continue;
        }
        if (ifd->count==0 || ifd->count>SIZE_MAX/unit) goto invalid;
        size_t offsize = unit*ifd->count;
        if (offsize>4 || ifd->type==TIFF_TYPE_ASCII) {
            //PRINT_MESG("Malloc Ex_Value. Tag = %d, Length = %d\n", ifd->tag, offsize);
            if (offsize>4 && !tiff_range(length, ifd->value, offsize)) goto invalid;
            if (offsize==SIZE_MAX) goto invalid;
            ifd->ex_value = malloc(offsize+1);
            if (ifd->ex_value==NULL) goto invalid;
            if (offsize>4) {
                memcpy(ifd->ex_value, buf+ifd->value, offsize);
                tiff_array_to_host((unsigned char*)ifd->ex_value, ifd->type, offsize, little);
            }
            else memcpy(ifd->ex_value, &ifd->value, offsize);   // ASCII: ファイル上の並びのまま
            ((unsigned char*)ifd->ex_value)[offsize] = '\0';
        }

        // Tag
        switch(ifd->tag) {

          case TIFF_TAG_WIDTH:
            width  = get_tiff_uint_field(ifd, 0);
            break;

          case TIFF_TAG_HEIGHT:
            height = get_tiff_uint_field(ifd, 0);
            break;

          case TIFF_TAG_DEPTH:
            if (ifd->count==1) depth = get_tiff_uint_field(ifd, 0);
            else if (ifd->count>=2) {
                for (j=0, depth=0; j<(int)ifd->count; j++) {
                    unsigned int bits = get_tiff_uint_field(ifd, j);
                    if (bits>(unsigned int)(INT_MAX-7-depth)) goto invalid;
                    depth += (int)bits;
                }
            }
            if (depth<=0 || depth>INT_MAX-7) goto invalid;
            bdepth = (depth+7)/8;
            break;

          case TIFF_TAG_COMP:
            comp = get_tiff_uint_field(ifd, 0);
            if (comp!=1) {
                //PRINT_MESG("PROC_TIFF_IFD: In this version, I can not processes compressed TIFF imgae!!\n");
                ptr->type = -1;
            }
            break;

          case TIFF_TAG_COLOR:
            color = get_tiff_uint_field(ifd, 0);
            if (color==3) {
                //PRINT_MESG("PROC_TIFF_IFD: In this version, I can not processes Color Map!!\n");
                ptr->type = -1;
            }
            break;

          // STRIP
          case TIFF_TAG_STRIP:
            if (vp.gp!=NULL || width<=0 || height<=0 ||
                (size_t)width>length/(size_t)height/(size_t)bdepth) goto invalid;
            vp = make_MSGraph(width, height, 1, depth);
            if (vp.gp!=NULL) {
                capacity = (size_t)width*height*bdepth;
                if (ifd->count==1) {
                    size_t offset = get_tiff_uint_field(ifd, 0);
                    if (!tiff_range(length, offset, capacity)) goto invalid;
                    memcpy(vp.gp, buf+offset, capacity);
                }
                else {
                    strip_ifd = ifd;
                }
            }
            else {
                ptr->type = -2;
            }
            break;

          case TIFF_TAG_STRIP_CNT:
            if (ifd->count>1) {
                if (vp.gp==NULL || strip_ifd==NULL || strip_ifd->count!=ifd->count) goto invalid;
                size_t written = 0;
                for (j=0; j<(int)ifd->count; j++) {
                    size_t size = get_tiff_uint_field(ifd, j);
                    size_t offset = get_tiff_uint_field(strip_ifd, j);
                    if (size>capacity-written || !tiff_range(length, offset, size)) goto invalid;
                    memcpy(vp.gp+written, buf+offset, size);
                    written += size;
                }
            }
            break;

          // TILE
          case TIFF_TAG_TILE_WIDTH:
            tilew = get_tiff_uint_field(ifd, 0);
            break;

          case TIFF_TAG_TILE_HEIGHT:
            tileh = get_tiff_uint_field(ifd, 0);
            break;

          case TIFF_TAG_TILE_OFFSET:
            if (tilew>0 && tileh>0) {
                if (width<=0 || height<=0) goto invalid;
                int xnum = 1+(width-1)/tilew;
                int ynum = 1+(height-1)/tileh;
                if (xnum>INT_MAX/tilew || ynum>INT_MAX/tileh ||
                    ifd->count>(size_t)xnum*ynum ||
                    (size_t)tilew>SIZE_MAX/tileh/bdepth ||
                    (size_t)(xnum*tilew)>length/(size_t)(ynum*tileh)/(size_t)bdepth) goto invalid;
                if (vp.gp!=NULL) free_MSGraph(&vp);

                vp = make_MSGraph(tilew*xnum, tileh*ynum, 1, depth);
                if (vp.gp!=NULL) {
                    MSGraph mp = make_MSGraph(tilew, tileh, 1, depth);
                    if (mp.gp==NULL) goto invalid;
                    size_t size = (size_t)tilew*tileh*bdepth;

                    for (j=0; j<(int)ifd->count; j++) {             // Block
                        size_t img_ptr = get_tiff_uint_field(ifd, j);
                        if (!tiff_range(length, img_ptr, size)) {
                            free_MSGraph(&mp);
                            goto invalid;
                        }
                        memcpy(mp.gp, buf+img_ptr, size);

                        int k, l, m;
                        int ii = j%xnum;
                        int jj = j/xnum;
                        for (k=0; k<tileh; k++) {
                            int kk = k*tilew;
                            size_t yy = (size_t)(jj*tileh + k)*vp.xs;
                            for (l=0; l<tilew; l++) {
                                size_t ll = (size_t)(kk + l)*bdepth;
                                size_t xx = (yy + ii*tilew + l)*bdepth;
                                for (m=0; m<bdepth; m++) {
                                    vp.gp[xx+m] = mp.gp[ll+m];
                                }
                            }
                        }
                    }
                    free_MSGraph(&mp);
                }
                else {
                    ptr->type = -2;
                }
            }
            break;

          case TIFF_TAG_TILE_BYTE:
            {
                if (tilew<=0 || tileh<=0 || (size_t)tilew>SIZE_MAX/tileh/bdepth) goto invalid;
                size_t block = (size_t)tilew*tileh*bdepth;
                for (j=0; j<(int)ifd->count; j++) {
                    int size = get_tiff_uint_field(ifd, j);
                    if (block!=(size_t)size) {
                        PRINT_MESG("PROC_TIFF_IFD: Not match Tile Size %zu != %d\n", block, size);
                        ptr->type = -1;
                    }
                }
            }
            break;
        }
        ifd++;
    }

    if (ptr->type<0) {
        free_MSGraph(&vp);
    }
    else {
        if (vp.gp!=NULL) {
            ptr->ex_value = (void*)malloc(sizeof(MSGraph));
            if (ptr->ex_value==NULL) goto invalid;
            memcpy(ptr->ex_value, &vp, sizeof(MSGraph));
        }
    }
    return;

invalid:
    free_MSGraph(&vp);
    ptr->type = -1;
}


/**
void  print_tiff_ifd(FILE* fp, TIFF_ifd* ifd, int max_values)

IFD の内容を fp に表示する．ifd が先頭の要素（tag==0）なら全てのエントリを，そうでなければそのエントリだけを表示する．
max_values は，1つのエントリで表示する値の数の上限．

@param  fp          出力先
@param  ifd         表示する IFD．NULL は不可
@param  max_values  1つのエントリで表示する値の数の上限
*/
void  print_tiff_ifd(FILE* fp, TIFF_ifd* ifd, int max_values)
{
    int  i;
    if (max_values<0) max_values = 0;

    if (ifd->tag==0) {
        int num = ifd->count;
        ifd++;
        for (i=1; i<=num; i++) {
            print_tiff_ifd_indiv(fp, ifd, max_values);
            ifd++;
        }
    }
    else {
        print_tiff_ifd_indiv(fp, ifd, max_values);
    }

}


/**
IFD のエントリ 1つの内容を fp に表示する．max_values は，表示する値の数の上限．

@param  fp          出力先
@param  ifd         表示するエントリ．NULL は不可
@param  max_values  表示する値の数の上限
*/
void  print_tiff_ifd_indiv(FILE* fp, TIFF_ifd* ifd, int max_values)
{
    int  i;
    if (max_values<0) max_values = 0;

    fprintf(fp, "%5d %2d %d -> ", ifd->tag, ifd->type, ifd->count);

    if (ifd->ex_value!=NULL) {
        int count = Min((int)ifd->count, max_values);

        if (ifd->type==TIFF_TYPE_ASCII) {
            fprintf(fp, " %s", get_tiff_ascii_field(ifd, 0));
        }
        else if (ifd->type==TIFF_TYPE_SOHRT || ifd->type==TIFF_TYPE_SSHORT) {
            for (i=0; i<count; i++) fprintf(fp, " %d", get_tiff_uint_field(ifd, i));
        }
        else if (ifd->type==TIFF_TYPE_LONG || ifd->type==TIFF_TYPE_SLONG) {
            for (i=0; i<count; i++) fprintf(fp, " %d", get_tiff_uint_field(ifd, i));
        }
        else if (ifd->type==TIFF_TYPE_RATIONAL || ifd->type==TIFF_TYPE_SRATIONAL) {
            for (i=0; i<count; i++) fprintf(fp, " %d/%d", get_tiff_uint_field(ifd, 2*i), get_tiff_uint_field(ifd, 2*i+1));
        }
        else if (ifd->type==TIFF_TYPE_FLOAT || ifd->type==TIFF_TYPE_DOUBLE) {
            for (i=0; i<count; i++) fprintf(fp, " %f", get_tiff_double_field(ifd, i));
        }
        else if (count>0) fprintf(fp, " PRINT_TIFF_IFD_INDIV: not supported IFD type => %d", ifd->type);

        if (ifd->type!=TIFF_TYPE_ASCII && count<(int)ifd->count && count!=0) fprintf(fp, " .......");
    }
    else fprintf(fp, " %d", ifd->value);

    fprintf(fp, "\n");
    fflush(fp);
}


/**
IFD（エントリの配列）を，各エントリの値の領域を含めて解放する．先頭の要素の ex_value にある画像の画素の領域は解放しない．

@param  ifd  解放する IFD の配列
*/
void  free_TIFF_ifd(TIFF_ifd* ifd)
{
    if (ifd==NULL) return;
    if (ifd->tag==0) {
        for (uDWord i=1; i<=ifd->count; i++) free(ifd[i].ex_value);
    }
    freeNull(ifd->ex_value);
    free(ifd);
}


/**
NULL で終わる IFD の配列 ptr_ifd を，画像のデータも含めて全て解放する．

@param  ptr_ifd  解放する配列．NULL なら何もしない
*/
void  free_TIFF_ifd_dem(TIFF_ifd** ptr_ifd)
{
    if (ptr_ifd==NULL) return;

    TIFF_ifd** ptr = ptr_ifd;
    while ((*ptr)!=NULL) {
        if ((*ptr)->tag==0) {
            if ((*ptr)->ex_value!=NULL) {
                free_MSGraph((MSGraph*)(*ptr)->ex_value);
            }
        }

        free_TIFF_ifd(*ptr);
        ptr++;
    }

    free(ptr_ifd);
}


/**
char*  get_tiff_ascii_field(TIFF_ifd* ifd, int offset)

ASCII 型のエントリの文字列の，offset 番目の文字へのポインタを返す．型が違う，値が無い，範囲外の場合は NULL．
戻り値は ifd の内部を指すので，free() しないこと．

@param  ifd     ASCII 型のエントリ
@param  offset  文字の位置．0から数える．負の場合は 0 とみなす
@return 文字列へのポインタ
*/
char*  get_tiff_ascii_field(TIFF_ifd* ifd, int offset)
{
    if (ifd==NULL) return NULL;
    if (ifd->type!=TIFF_TYPE_ASCII) return NULL;
    if (offset<0) offset = 0;

    unsigned char* ptr = (unsigned char*)ifd->ex_value;     // C++ (C++Lib/GraphLib/TiffTool.cpp) でもコンパイルできるように明示的に変換
    if (ptr==NULL || (uDWord)offset>=ifd->count) return NULL;
    return (char*)(ptr + offset);
}


/**
unsigned int  get_tiff_uint_field(TIFF_ifd* ifd, int offset)

整数型（SHORT，LONG と，その符号付き）または分数型のエントリの，offset 番目の値を返す．

@param  ifd     IFD のエントリ
@param  offset  値の番号．0 から数える．負数は 0 とみなす．分数型は 2n が分子，2n+1 が分母
@return 値．型が違う，範囲外，値が無い場合は 0（値の 0 と区別できない）．
*/
unsigned int  get_tiff_uint_field(TIFF_ifd* ifd, int offset)
{
    if (ifd==NULL) return 0;
    if (ifd->type!=TIFF_TYPE_SOHRT    && ifd->type!=TIFF_TYPE_SSHORT &&
        ifd->type!=TIFF_TYPE_LONG     && ifd->type!=TIFF_TYPE_SLONG  &&
        ifd->type!=TIFF_TYPE_RATIONAL && ifd->type!=TIFF_TYPE_SRATIONAL) return 0;
    if (offset<0) offset = 0;

    size_t len  = get_tiff_type_length(ifd->type);
    size_t unit = (ifd->type==TIFF_TYPE_RATIONAL || ifd->type==TIFF_TYPE_SRATIONAL) ? 4 : len;
    if ((size_t)offset>=(size_t)ifd->count*(len/unit)) return 0;

    if ((size_t)ifd->count*len<=4) {        // 値フィールドに入っている
        if (unit==4) return ifd->value;
        return (ifd->value>>(16*offset))&0xffff;
    }

    unsigned char* ptr = (unsigned char*)ifd->ex_value;
    if (ptr==NULL) return 0;
    if (unit==2) {
        unsigned short value;
        memcpy(&value, ptr + (size_t)offset*2, sizeof(value));
        return value;
    }
    unsigned int value;
    memcpy(&value, ptr + (size_t)offset*4, sizeof(value));
    return value;
}


/**
double  get_tiff_double_field(TIFF_ifd* ifd, int offset)

浮動小数点型（FLOAT，DOUBLE）のエントリの，offset 番目の値を返す．

@param  ifd     IFD のエントリ
@param  offset  値の番号．0 から数える．負数は 0 とみなす
@return 値．型が違う，範囲外，値が無い場合は 0.0（値の 0.0 と区別できない）．
*/
double  get_tiff_double_field(TIFF_ifd* ifd, int offset)
{
    if (ifd==NULL) return 0.0;
    if (ifd->type!=TIFF_TYPE_FLOAT && ifd->type!=TIFF_TYPE_DOUBLE) return 0.0;
    if (offset<0) offset = 0;
    if ((uDWord)offset>=ifd->count) return 0.0;

    size_t len = get_tiff_type_length(ifd->type);
    if ((size_t)ifd->count*len<=4) {        // 値フィールドに入っている (FLOAT 1個)
        float value;
        uDWord bits = ifd->value;
        memcpy(&value, &bits, sizeof(value));
        return value;
    }

    unsigned char* ptr = (unsigned char*)ifd->ex_value;
    if (ptr==NULL) return 0.0;
    if (len==4) {
        float value;
        memcpy(&value, ptr + (size_t)offset*4, sizeof(value));
        return value;
    }
    double value;
    memcpy(&value, ptr + (size_t)offset*8, sizeof(value));
    return value;
}


/**
TIFF のデータ型 type の 1要素の長さ（バイト）を返す．不明な型は 0．

@param  type  TIFF のデータの型 (1～12)
@return 1つの値の長さ（バイト）．範囲外の場合は 0
*/
int  get_tiff_type_length(short type)
{
    int  byte_num[] = {0, 1, 1, 2, 4, 8, 1, 1, 2, 4, 8, 4, 8};

    if (type>0 && type<13) return byte_num[type];
    return 0;
}


/**
IFD からタグ tag のエントリを探す．戻り値は ifd の内部を指すので，解放しないこと．見つからない場合は NULL．

@param  ifd  検索する IFD の配列の先頭，または 1つのエントリ
@param  tag  検索するタグ番号．0 は不可
@return 見つかったエントリ．ifd の内部を指す．見つからない場合は NULL
*/
TIFF_ifd*  find_tiff_ifd(TIFF_ifd* ifd, unsigned short tag)
{
    if (ifd==NULL || tag==0) return NULL;

    int i;
    int count = ifd->count;

    if (ifd->tag!=0) {
        if (ifd->tag==tag) return ifd;
        else return NULL;
    }

    ifd++;
    for (i=0; i<count; i++) {
        if (ifd->tag==tag) return ifd;
        ifd++;
    }
    return NULL;    
}

