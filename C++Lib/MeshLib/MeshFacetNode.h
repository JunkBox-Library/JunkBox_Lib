#ifndef  __JBXL_CPP_MESHFACETNODE_H_
#define  __JBXL_CPP_MESHFACETNODE_H_

/**
@brief    メッシュの 1つの面のポリゴンデータ (頂点，法線，UV，重み，マテリアル) を保持するリスト構造のクラス MeshFacetNode の定義
@file     MeshFacetNode.h
*/

#include  "tools++.h"
#include  "txml.h"

#include  "TriBrep.h"
#include  "Rotation.h"
#include  "AffineTrans.h"
#include  "ContourBaseData.h"
#include  "MaterialParam.h"

#include  <vector>


namespace jbxl {


//#define   JBXL_MATERIALID_RAND_LEN  8
#define   JBXL_MATERIAL_PREFIX      "#MATERIAL_"


/////////////////////////////////////////////////////////////////////////////////////////////////////////
// MeshFacetNode: for Facet Data 
//

/**
@brief MeshObject の Polygonデータ（1面）を格納するクラス．リスト構造を取る．

data_index[i*3], data_index[i*3+1], data_index[i*3+2] が示す vertex_value, normal_value, texcrd_value で一つの面（3角ポリゴン）を形成する．
例えば，vertex_value[data_index[i*3]], vertex_value[data_index[i*3+1]], vertex_value[data_index[i*3+2]] で3角ポリゴン座標を表す．

旧バージョンから名前変更：MeshObjectNode -> MeshFacetNode
*/
class  MeshFacetNode
{
public:
    Buffer  material_id;            ///< マテリアルを識別するID．JBXL_MATERIAL_PREFIX で始まる．
    bool    same_material;          ///< 他の Node が既に同じマテリアルを使用している．
    int     facet_no;               ///< 面（Polygon）番号

    MaterialParam  material_param;  ///< マテリアルパラメータ

    int     num_index;              ///< 頂点の延べ数．num_polygon*MeshObjectData::num_vcount (num_polygon*3)（data_index の要素数）
    int     num_polygon;            ///< ポリゴンの数
    int     num_vertex;             ///< 頂点のデータ数．（vertex_value, normal_value の要素数）
    int     num_texcrd;             ///< テクスチャ画像の座標数．通常は num_vertex に等しい．（texcrd_value の要素数）

    int*             data_index;    ///< インデックスデータ．要素数は num_index
    Vector<double>*  vertex_value;  ///< 頂点データの並び．要素数は num_vertex
    Vector<double>*  normal_value;  ///< 法線ベクトルデータの並び．要素数は num_vertex
    UVMap<double>*   texcrd_value;  ///< テクスチャマップの並び．要素数は num_texcrd
    ArrayParam<int>* weight_value;  ///< 頂点の重み．Jointを持つデータに使用される．要素数は num_vertex. 各 weight_value[i] の値は トータルで正規化される必要がある．

    MeshFacetNode* next;
    MeshFacetNode* prev;

public:
    MeshFacetNode(void) { init();}
    virtual ~MeshFacetNode(void) { free();}

    void    init(void);   ///< 空の状態にする．持っている領域は解放しない
    void    free(void);   ///< データ，材質，マテリアル ID を解放する．次のノードは解放しない
//    void    free_all(void);
    void    free_value(void);   ///< インデックス，頂点，法線，UV，重みの配列を解放する
    void    del_nodes(MeshFacetNode* next);
    void    clear(void);   ///< 解放して，空の状態に戻す

    void    set (int vertex,   int polygon,   int vcount=3);   ///< 頂点数とポリゴン数を設定する．領域は確保しない（確保は getm()）
    bool    getm(int vertex=0, int polygon=0, int vcount=0);    ///< メモリの確保

    //
    void    setFacetNo(int no) { if (no>=0) facet_no = no;}   ///< 面の番号を設定する．負の値は無視する
    void    setMaterialParam(MaterialParam param);
    void    delMaterialParam(void) { material_param.clear();}   ///< 材質を解放して，既定値に戻す

    /// マテリアル ID を設定する．str が JBXL_MATERIAL_PREFIX で始まる場合は，そのまま使う．
    /// それ以外は JBXL_MATERIAL_PREFIX，テクスチャの名前，str から作る．テクスチャの名前が無い場合は ID を設定しない．
    void    setMaterialID(const char* str);
    void*   getMaterialID(void) { return _tochar(material_id.buf);}   ///< マテリアル ID の文字列を返す．禁 free

    void    execAffineTransUVMap(UVMap<double>* uvmap=NULL, int num=-1);   ///< テクスチャの変換を UV に適用する．uvmap が NULL なら自分の UV，num が -1 なら全ての UV が対象
    UVMap<double>*  generatePlanarUVMap(Vector<double> scale, UVMap<double>* uvmap=NULL);

public:
    bool    computeVertexDirect(ContourBaseData* facetdata);
    bool    computeVertexByBREP(ContourBaseData* facetdata);
    bool    computeVertexDirect(Vector<double>* vtx, Vector<double>* nml, UVMap<double>* map, ArrayParam<int>* wgt, int num, int vcount=3);
    bool    computeVertexByBREP(Vector<double>* vtx, Vector<double>* nml, UVMap<double>* map, ArrayParam<int>* wgt, int num, int vcount=3);
};


inline void  freeMeshFacetNode(MeshFacetNode*& node) { if(node!=NULL) { node->free(); delete node; node=NULL;} }
void  freeMeshFacetList(MeshFacetNode*& node);

MeshFacetNode*  DelMeshFacetNode(MeshFacetNode* node);
MeshFacetNode*  AddMeshFacetNode(MeshFacetNode* list, MeshFacetNode* node);

int   FillZeroNormals(const Vector<double>* vertex, Vector<double>* normal, int num_vertex, const int* index, int num_index);   ///< 零ベクトルの法線を最初の退化していない三角形の面の法線（無ければ (0,0,1)，n=1）で補う．補った数，JBXL_ARGS_ERROR: 引数エラー
int   FillEmptyWeights(MeshFacetNode* facet);   ///< 重みの無い頂点に最も近い頂点の重みをコピー．0: 正常，1: 重みを持つ頂点が無い，負数: エラー


/// 重みの補完先 (重みを持たない頂点) と補完元 (最も近い重みを持つ頂点)．FindEmptyWeightSources() の結果
struct  EmptyWeightSource
{
    MeshFacetNode* dst_facet;       ///< 補完先の FACET
    int            dst_index;       ///< 補完先の頂点の番号
    MeshFacetNode* src_facet;       ///< 補完元の FACET (weight_value は NULL でない)
    int            src_index;       ///< 補完元の頂点の番号
};

/// FillEmptyWeights() の補完元の選択だけを行う (重みは変更しない)．0: 正常 (補完不要の場合 sources は空)，1: 重みを持つ頂点が無い，負数: エラー
int   FindEmptyWeightSources(MeshFacetNode* facet, std::vector<EmptyWeightSource>& sources);
/// FindEmptyWeightSources() の結果に従って重みをコピーする．0: 正常，JBXL_MALLOC_ERROR: 確保の失敗 (一部だけコピーされている)
int   CopyEmptyWeights(const std::vector<EmptyWeightSource>& sources);


}       // namespace

#endif

