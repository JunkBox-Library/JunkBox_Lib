#ifndef  __JBL_SHAPE_FILE_H_
#define  __JBL_SHAPE_FILE_H_

/**
@brief    Shapefile (.shx, .shp) の読み込み用の型 ShapeIndex，Shape の種類の定数，ポリゴンの輪郭を画像に描画する関数の宣言
@file     shape_file.h
@author   Fumi.Iseki (C)

SHAPE_TYPE_... は Shapefile の仕様にある種類の番号である．このライブラリが描画できるのは SHAPE_TYPE_POLYGON だけで，
属性 (.dbf) と座標参照系 (.prj) は扱わない．対応範囲の詳細は実装側のファイルの説明を参照．
*/

#include  "gio.h"
#include  "graph.h"

//#include  "jpeg_tool.h"

#define SHAPE_TYPE_NULL_SHAPE   0   ///< 形状の無いレコード
#define SHAPE_TYPE_POINT        1   ///< 点
#define SHAPE_TYPE_POLY_LINE    3   ///< 折れ線
#define SHAPE_TYPE_POLYGON      5   ///< ポリゴン．描画できるのはこの種類だけ
#define SHAPE_TYPE_MULTI_POINT  8   ///< 複数の点
#define SHAPE_TYPE_POINTZ       11  ///< Z 座標を持つ点
#define SHAPE_TYPE_MULTI_PATCH  31  ///< 複数の面


/**
Shapefile のインデックスファイル (.shx) の 1レコード分の情報

read_shape_index_file() が，レコードの数だけの配列にして返す．offset と size の単位は，ファイルの値のままの 16ビット語（2バイト）である．
*/
typedef struct {
    int  datanum;   ///< レコードの番号．0から数える
    int  offset;    ///< メインファイル (.shp) の先頭からレコードの先頭までの位置（16ビット語単位）
    int  size;      ///< レコードの内容の長さ（16ビット語単位．レコードヘッダを含まない）
    int  type;      ///< ファイルヘッダにある Shape の種類 (SHAPE_TYPE_...)．全ての要素で同じ値
    int  maxnum;    ///< レコードの総数（配列の要素の数）．全ての要素で同じ値
} ShapeIndex;


////////////////////////////////////////////////////////////////////////////////////////////////////

ShapeIndex* read_shape_index_file(FILE* fp);
BSGraph*    read_shape_main_file(ShapeIndex* idx, BSGraph* mp, vector og, vector dd, FILE* fp);

void  draw_shape_polygon(ShapeIndex* idx, BSGraph* mp, vector og, vector dd, int cc, FILE* fp);


#endif


