/**
@brief    Shapefile のインデックスファイル (.shx) の読み込みと，メインファイル (.shp) のポリゴンの輪郭の 8bit 画像への描画
@file
@author   Fumi.Iseki (C)

処理の流れは次の通り．
<ul>
<li>read_shape_index_file() で .shx を読み，各レコードの位置と長さを ShapeIndex の配列に格納する．</li>
<li>read_shape_main_file() で .shp の各レコードを読み，draw_shape_polygon() で輪郭線を画像 (BSGraph) に描く．</li>
</ul>

対応範囲
<ul>
<li>対応する Shape の種類はポリゴン (SHAPE_TYPE_POLYGON) だけである．NULL Shape のレコードは読み飛ばす．ポイント，ポリライン，Z・M 付きの型，マルチパッチには対応しない．</li>
<li>1つのポリゴンが複数のパート (環) を持つ場合は，パートごとに輪郭線を描く．内部は塗りつぶさない．</li>
<li>座標はファイルの x, y をそのまま使用する．原点 og と 1画素当たりの大きさ dd で画素の位置に換算し，y の大きい方を画像の上にする．</li>
<li>属性ファイル (.dbf) と座標参照系のファイル (.prj) は読み込まない．座標系の変換と Shapefile の書き出しは行わない．</li>
</ul>
*/

#include <limits.h>
#include <stdint.h>
#include  "shape_file.h"
#include  "jbxl_state.h"


static int shape_seek(FILE* fp, int64_t offset)
{
    return offset>=0 && offset<=LONG_MAX && fseek(fp, (long)offset, SEEK_SET)==0;
}


static int shape_read_int(FILE* fp, int* value, int big_endian)
{
    unsigned char bytes[4];
    if (fread(bytes, 1, sizeof(bytes), fp)!=sizeof(bytes)) return FALSE;
    *value = big_endian ? int_from_big_endian(bytes) : int_from_little_endian(bytes);
    return TRUE;
}


/**
ShapeIndex* read_shape_index_file(FILE* fp)

Shape のインデックスファイル（.shx）を読み込む．

@param  fp  インデックスファイル．この関数では閉じない
@return インデックスの配列．要素の数は，各要素の maxnum に入る．要 free()
@retval NULL  形式の間違い，読み込みエラー，メモリ不足
*/
ShapeIndex* read_shape_index_file(FILE* fp)
{
    int magic, type;
    if (fp==NULL || !shape_seek(fp, 0) || !shape_read_int(fp, &magic, TRUE) || magic!=9994 ||
        !shape_seek(fp, 32) || !shape_read_int(fp, &type, FALSE) || fseek(fp, 0, SEEK_END)!=0) return NULL;
    long length = ftell(fp);
    if (length<=100 || (length-100)%8!=0 || (length-100)/8>INT_MAX) return NULL;
    int count = (int)((length-100)/8);
    if ((size_t)count>SIZE_MAX/sizeof(ShapeIndex) || !shape_seek(fp, 100)) return NULL;

    ShapeIndex* index = (ShapeIndex*)calloc((size_t)count, sizeof(*index));
    if (index==NULL) return NULL;
    for (int i=0; i<count; i++) {
        if (!shape_read_int(fp, &index[i].offset, TRUE) || index[i].offset<50 ||
            !shape_read_int(fp, &index[i].size, TRUE) || index[i].size<0) {
            free(index);
            return NULL;
        }
        index[i].datanum = i;
        index[i].type = type;
        index[i].maxnum = count;
    }
    return index;
}


/**
BSGraph*  read_shape_main_file(ShapeIndex* idx, BSGraph* mp, vector og, vector dd, FILE* fp)

Shape のメインファイル（.shp）を読み込んで，画像に描画する．対応している形式は SHAPE_TYPE_POLYGON だけ．
描画の結果は戻り値の state を調べること．

@param  idx  read_shape_index_file() で得たインデックス
@param  mp   描画する画像．NULL なら新しく作る．mp->gp が NULL なら，ファイルの範囲と dd から大きさを決めて画像の領域を確保する
@param  og   画像の原点に対応する座標．この関数が画像の領域を確保する場合は使わない（ファイルの範囲の左上にする）
@param  dd   1画素の大きさ．0以下または有限でない成分は 1.0 とみなす
@param  fp   メインファイル．この関数では閉じない
@return 描画した画像．mp が NULL だった場合は，戻り値の領域と gp の解放が必要．
@retval NULL  引数の誤り，形式の間違い，対応していない形式，メモリ不足
*/
BSGraph*  read_shape_main_file(ShapeIndex* idx, BSGraph* mp, vector og, vector dd, FILE* fp)
{
    double xmin, ymin, zmin, xmax, ymax, zmax;
    unsigned char rdbyte[8];
    int magic, type;
    if (idx==NULL || fp==NULL || !shape_seek(fp, 0) ||
        !shape_read_int(fp, &magic, TRUE) || magic!=9994 ||
        !shape_seek(fp, 32) || !shape_read_int(fp, &type, FALSE) ||
        idx->type!=type || type!=SHAPE_TYPE_POLYGON) return NULL;

    // Bounding Box
    if (!shape_seek(fp, 36)) return NULL;
    if (fread(rdbyte, 1, sizeof(rdbyte), fp)!=sizeof(rdbyte)) return NULL;
    xmin = double_from_little_endian((void*)rdbyte);
    if (fread(rdbyte, 1, sizeof(rdbyte), fp)!=sizeof(rdbyte)) return NULL;
    ymin = double_from_little_endian((void*)rdbyte);
    if (fread(rdbyte, 1, sizeof(rdbyte), fp)!=sizeof(rdbyte)) return NULL;
    xmax = double_from_little_endian((void*)rdbyte);
    if (fread(rdbyte, 1, sizeof(rdbyte), fp)!=sizeof(rdbyte)) return NULL;
    ymax = double_from_little_endian((void*)rdbyte);
    if (fread(rdbyte, 1, sizeof(rdbyte), fp)!=sizeof(rdbyte)) return NULL;
    zmin = double_from_little_endian((void*)rdbyte);
    if (fread(rdbyte, 1, sizeof(rdbyte), fp)!=sizeof(rdbyte)) return NULL;
    zmax = double_from_little_endian((void*)rdbyte);

    //
    int allocated = (mp==NULL);
    if (allocated) {
        mp = (BSGraph*)calloc(1, sizeof(*mp));
        if (mp==NULL) return NULL;
    }
    if (!isfinite(dd.x) || dd.x<=0.0) dd.x = 1.0;
    if (!isfinite(dd.y) || dd.y<=0.0) dd.y = 1.0;
    if (!isfinite(dd.z) || dd.z<=0.0) dd.z = 1.0;
    if (mp->gp==NULL) {
        double xsize = (xmax-xmin)/dd.x;
        double ysize = (ymax-ymin)/dd.y;
        double zsize = (zmax-zmin)/dd.z;
        if (!isfinite(xsize) || xsize<0 || xsize>=INT_MAX-1 ||
            !isfinite(ysize) || ysize<0 || ysize>=INT_MAX-1 ||
            !isfinite(zsize) || zsize<0 || zsize>=INT_MAX-1) {
            if (allocated) free(mp);
            return NULL;
        }
        *mp = make_BSGraph((int)xsize+1, (int)ysize+1, (int)zsize+1);
        if (mp->gp==NULL) {
            if (allocated) free(mp);
            return NULL;
        }
        og  = set_vector(xmin, ymax, zmin);
    }

    //
    mp->state = JBXL_NORMAL;
    switch(idx->type) {

      case SHAPE_TYPE_POLYGON :
        draw_shape_polygon(idx, mp, og, dd, 255, fp);
        break;
    }

    return mp;
}


/**
void  draw_shape_polygon(ShapeIndex* idx, BSGraph* mp, vector og, vector dd, int cc, FILE* fp)

Shape のメインファイルにある全てのポリゴンの輪郭を，画像に描画する．read_shape_main_file() から呼び出される．

@param      idx  インデックス
@param[out] mp   描画する画像．データが不正な場合は state にエラー番号が入る
@param      og   画像の原点に対応する座標．og.z は描画する面（Z 方向）の番号
@param      dd   1画素の大きさ．x と y は正の有限の値
@param      cc   描画する画素値
@param      fp   メインファイル
*/
void  draw_shape_polygon(ShapeIndex* idx, BSGraph* mp, vector og, vector dd, int cc, FILE* fp)
{
    long length;        // goto より前で宣言する（C++ では初期化を飛び越える goto はエラー）
    int  plane;
    if (mp==NULL) return;
    if (idx==NULL || fp==NULL || mp->gp==NULL || !isfinite(dd.x) ||
        !isfinite(dd.y) || dd.x<=0 || dd.y<=0) goto invalid;
    if (fseek(fp, 0, SEEK_END)!=0) goto invalid;
    length = ftell(fp);
    if (length<100) goto invalid;

    plane = isfinite(og.z) && og.z>=0 && og.z+0.5<mp->zs ? (int)(og.z+0.5) : 0;
    for (int i=0; i<idx->maxnum; i++) {
        const ShapeIndex* record = &idx[i];
        int64_t start = (int64_t)record->offset*2+8;
        int64_t bytes = (int64_t)record->size*2;
        int type;
        if (start<108 || start>length || bytes<4 || bytes>length-start ||
            !shape_seek(fp, start) || !shape_read_int(fp, &type, FALSE)) goto invalid;
        if (type==SHAPE_TYPE_NULL_SHAPE) continue;

        int parts, points;
        if (type!=SHAPE_TYPE_POLYGON || bytes<44 || !shape_seek(fp, start+36) ||
            !shape_read_int(fp, &parts, FALSE) || !shape_read_int(fp, &points, FALSE) ||
            parts<=0 || points<parts || 44+(int64_t)parts*4+(int64_t)points*16>bytes) goto invalid;

        int end = 0;
        for (int j=0; j<parts; j++) {
            int first = end;
            if (!shape_seek(fp, start+44+(int64_t)j*4) ||
                !shape_read_int(fp, &first, FALSE) || first!=end) goto invalid;
            end = points;
            if (j+1<parts && !shape_read_int(fp, &end, FALSE)) goto invalid;
            if (end<=first || end>points ||
                !shape_seek(fp, start+44+(int64_t)parts*4+(int64_t)first*16)) goto invalid;

            int ox = 0, oy = 0;
            for (int k=first; k<end; k++) {
                unsigned char point[16];
                if (fread(point, 1, sizeof(point), fp)!=sizeof(point)) goto invalid;
                double x = (double_from_little_endian(point)-og.x)/dd.x+0.5;
                double y = (og.y-double_from_little_endian(point+8))/dd.y+0.5;
                if (!isfinite(x) || !isfinite(y) || fabs(x)>INT_MAX/4 || fabs(y)>INT_MAX/4) goto invalid;
                if (k!=first) bline3d(*mp, ox, oy, plane, (int)x, (int)y, plane, cc);
                ox = (int)x;
                oy = (int)y;
            }
        }
    }
    return;

invalid:
    mp->state = JBXL_GRAPH_HEADER_ERROR;
}
