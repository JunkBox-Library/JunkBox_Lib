#ifndef  __JBXL_CPP_GLTF_TOOL_H_
#define  __JBXL_CPP_GLTF_TOOL_H_

/**
@brief    メッシュデータを glTF/glb 形式で出力するクラス GLTFData と，ノード，骨格，glb のヘッダの型の宣言
@file     GLTFDataTool.h

  glTF/glb ファイル用ツール

  JBXL glTF/glb Tool Library (C) 2027 v1.4.0 by Fumi.Iseki and Austin Tate
*/

#include  "tools++.h"
#include  "txml.h"
#include  "tjson.h"

#include  "TriBrep.h"
#include  "Rotation.h"
#include  "ContourBaseData.h"
#include  "MaterialParam.h"
#include  "MeshObjectData.h"

#include  <vector>
#include  <string>


namespace jbxl {

#define  JBXL_GLTF_COPYRIGHT     "glTF/glb"
#define  JBXL_GLTF_GENERATOR     "JBXL glTF/glb Tool Library (C) 2024 v1.0 by Fumi.Iseki and Austin Tate"
#define  JBXL_GLTF_VERSION       "2.0"

#define  JBXL_GLB_HEADER         "glTF"
#define  JBXL_GLB_VERSION        2.0
#define  JBXL_GLB_TYPE_JSON      "JSON"
#define  JBXL_GLB_TYPE_BIN       "BIN\0"

#define  JBXL_GLTF_BIN_AOS       1
#define  JBXL_GLTF_BIN_SOA       2


// accessors
#define  JBXL_GLB_ACCESSORS_PNG_IMAGE   "{\"bufferView\":%d,\"mimeType\":\"image/png\"}"
#define  JBXL_GLB_MAX_LENGTH             0xffffffffULL       ///< glb ファイル全体の最大長（ヘッダの length は uDWord）
#define  JBXL_GLB_ACCESSORS_JPEG_IMAGE  "{\"bufferView\":%d,\"mimeType\":\"image/jpeg\"}"

#define  JBXL_GLTF_BUFFERS_BIN    "{\"uri\":\"%s\",\"byteLength\":%u}"
#define  JBXL_GLTF_BUFFERS_B64    "{\"uri\":\"data:application/octet-stream;base64,%s\",\"byteLength\":%u}"

#define  JBXL_GLTF_VIEWS          "{\"buffer\":%d,\"byteOffset\":%u,\"byteLength\":%u,\"byteStride\":%u,\"target\":34962}"
#define  JBXL_GLTF_VIEWS_ELEMENT  "{\"buffer\":%d,\"byteOffset\":%u,\"byteLength\":%u,\"target\":34963}"
//#define  JBXL_GLTF_VIEWS_IBM      "{\"buffer\":%d,\"byteOffset\":%u,\"byteLength\":%u,\"byteStride\":%u}"
#define  JBXL_GLTF_VIEWS_DATA     "{\"buffer\":%d,\"byteOffset\":%u,\"byteLength\":%u}"

#define  JBXL_GLTF_ACCESSORS      "{\"bufferView\":%d,\"byteOffset\":%u,\"componentType\":%d,\"count\":%d,\"type\":\"%s\"}"
#define  JBXL_GLTF_ACCESSORS_S    "{\"bufferView\":%d,\"byteOffset\":%u,\"componentType\":%d,\"count\":%d,\"type\":\"%s\",\"max\":[%d],\"min\":[%d]}"
#define  JBXL_GLTF_ACCESSORS_V2   "{\"bufferView\":%d,\"byteOffset\":%u,\"componentType\":%d,\"count\":%d,\"type\":\"%s\",\"max\":[%f,%f],\"min\":[%f,%f]}"
#define  JBXL_GLTF_ACCESSORS_V3   "{\"bufferView\":%d,\"byteOffset\":%u,\"componentType\":%d,\"count\":%d,\"type\":\"%s\",\"max\":[%f,%f,%f],\"min\":[%f,%f,%f]}"
// min/max を文字列 (json_snprint_real() で作る．float の値を有効桁数 JBXL_GLTF_FLOAT_PREC で表し，小数点は '.') で埋め込む版．
// %f (小数点以下 6桁) では float の値に戻らない (Validator の ACCESSOR_MIN_MISMATCH 等になる) ので，出力にはこちらを使う．
#define  JBXL_GLTF_ACCESSORS_V2_STR "{\"bufferView\":%d,\"byteOffset\":%u,\"componentType\":%d,\"count\":%d,\"type\":\"%s\",\"max\":[%s,%s],\"min\":[%s,%s]}"
#define  JBXL_GLTF_ACCESSORS_V3_STR "{\"bufferView\":%d,\"byteOffset\":%u,\"componentType\":%d,\"count\":%d,\"type\":\"%s\",\"max\":[%s,%s,%s],\"min\":[%s,%s,%s]}"
#define  JBXL_GLTF_FLOAT_PREC     9     ///< JSON に float の値を書く有効桁数．IEEE 754 binary32 の値は 9桁で元の値に戻せる

#define  JBXL_GLTF_NODES_ROOT     "{\"name\":\"Root\"}"
#define  JBXL_GLTF_NODES_ARMATURE "{\"name\":\"Armature\"}"
#define  JBXL_GLTF_NODES_ARMATURE_N "{\"name\":\"Armature_%d\"}"
#define  JBXL_GLTF_NODES_MESH     "{\"name\":\"%s\",\"mesh\":%d}"
#define  JBXL_GLTF_NODES_SKIN     "{\"skin\":%d}"
#define  JBXL_GLTF_NODES_SKLTN    "{\"name\":%s}"    // It doesn't have to be \"%s\" 

#define  JBXL_GLTF_MESHES_PRIM    "{\"indices\":%d,\"attributes\":{\"POSITION\":%d,\"NORMAL\":%d,\"TEXCOORD_0\":%d},\"material\":%d,\"mode\":4}"
#define  JBXL_GLTF_MESHES_PRIM_JW "{\"indices\":%d,\"attributes\":{\"POSITION\":%d,\"NORMAL\":%d,\"TEXCOORD_0\":%d,\"JOINTS_0\":%d,\"WEIGHTS_0\":%d},\"material\":%d,\"mode\":4}"
// material を持たないプリミティブ (テクスチャ名が無く material_id が空の場合)
#define  JBXL_GLTF_MESHES_PRIM_NOMTL    "{\"indices\":%d,\"attributes\":{\"POSITION\":%d,\"NORMAL\":%d,\"TEXCOORD_0\":%d},\"mode\":4}"
#define  JBXL_GLTF_MESHES_PRIM_JW_NOMTL "{\"indices\":%d,\"attributes\":{\"POSITION\":%d,\"NORMAL\":%d,\"TEXCOORD_0\":%d,\"JOINTS_0\":%d,\"WEIGHTS_0\":%d},\"mode\":4}"
#define  JBXL_GLTF_SKINS          "{\"inverseBindMatrices\":%d}"      // skeleton と joints は closeSolid() で追加する
//#define  JBXL_GLTF_MTLS           "{\"name\":\"%s\",\"pbrMetallicRoughness\":{\"baseColorFactor\":[%f,%f,%f,%f],\"baseColorTexture\":{\"index\":%d,\"texCoord\":0}}}"

#define  JBXL_GLTF_TEXTURES       "{\"source\":%d}"
//#define  JBXL_GLTF_TEXTURES       "{\"source\":%d, \"sampler\":%d}"
#define  JBXL_GLTF_IMAGES         "{\"uri\":\"%s\"}"

#define  JBXL_GLTF_MTLS_NAME_PBR  "{\"name\":\"%s\",\"pbrMetallicRoughness\":{\"baseColorTexture\":{\"index\":%d,\"texCoord\":0}}}"
#define  JBXL_GLTF_MTLS_BCOLORF   "{\"baseColorFactor\":[%f,%f,%f,%f]}"
#define  JBXL_GLTF_MTLS_METALF    "{\"metallicFactor\":%f}"
#define  JBXL_GLTF_MTLS_ROUGHF    "{\"roughnessFactor\":%f}"

#define  JBXL_GLTF_MTLS_CUTOFF    "{\"alphaCutoff\":%f}"
#define  JBXL_GLTF_MTLS_EMISSIVE  "{\"emissiveFactor\":[%f,%f,%f]}"
// マテリアルの係数を文字列 (json_snprint_real() で作る) で埋め込む版．%f はロケール (LC_NUMERIC) によって小数点が ',' になる
#define  JBXL_GLTF_MTLS_BCOLORF_STR   "{\"baseColorFactor\":[%s,%s,%s,%s]}"
#define  JBXL_GLTF_MTLS_METALF_STR    "{\"metallicFactor\":%s}"
#define  JBXL_GLTF_MTLS_ROUGHF_STR    "{\"roughnessFactor\":%s}"
#define  JBXL_GLTF_MTLS_CUTOFF_STR    "{\"alphaCutoff\":%s}"
#define  JBXL_GLTF_MTLS_EMISSIVE_STR  "{\"emissiveFactor\":[%s,%s,%s]}"
#define  JBXL_GLTF_MTLS_EMISSIVE_TEX  "{\"emissiveTexture\":{\"index\":%d,\"texCoord\":0}}"
#define  JBXL_GLTF_MTLS_UNLIT     "{\"extensions\":{\"KHR_materials_unlit\":{}}}"
#define  JBXL_GLTF_EXT_UNLIT      "KHR_materials_unlit"



/// FACET の頂点座標などの最小値と最大値．GLTFData::getFacetMinMax() が設定するのは頂点座標だけ．
typedef struct _gltf_facet_min_max {
    int    index_max;
    int    index_min;
    float  vertex_x_max;
    float  vertex_x_min;
    float  vertex_y_max;
    float  vertex_y_min;
    float  vertex_z_max;
    float  vertex_z_min;
    float  normal_x_max;
    float  normal_x_min;
    float  normal_y_max;
    float  normal_y_min;
    float  normal_z_max;
    float  normal_z_min;
    float  texcrd_u_max;
    float  texcrd_u_min;
    float  texcrd_v_max;
    float  texcrd_v_min;
}  gltfFacetMinMax;


/// GLB ファイルのヘッダ (12Byte)．
typedef struct _glb_file_header {
    uDWord    magic;
    uDWord    version;
    uDWord    length;
}  glbFileHeader;
     

/// GLB のチャンク（JSON または BIN）．
typedef struct _glb_data_chunk {
    uDWord    length;   ///< データサイズ + PAD
    uDWord    type;
    uDWord    pad;      ///< 4Byte 境界のパッド
    uByte*    data;
}  glbDataChunk;


/// GLB に埋め込むテクスチャの情報のリスト．
typedef struct _glb_texture_info {
    uDWord    length;   ///< 画像データのサイズ
    uDWord    pad;      ///< 4Byte 境界のパッド
    Buffer*   fname;   ///< 画像ファイルのパス．所有する
    tJson*    json;   ///< images の uri のノードへの参照．所有しない
    struct _glb_texture_info* next; 
}  glbTextureInfo;



//////////////////////////////////////////////////////////////////////////////////////////
//
/**
 SHELLノード
*/
class  GLTFShellNode
{
public:
    GLTFShellNode() { this->init();}
    virtual ~GLTFShellNode(void) { this->free();}

public:
    unsigned int    shell_indexes;  ///< この SHELL での vi の総数
    unsigned int    shell_vertexes; ///< この SHELL での vv の総数 (vn, vu に対しても同じ数)

    bool            collider;   ///< コライダーを使用するか

    unsigned int    num_facets;     ///< この SHELL での FACET の総数   
    unsigned int*   facet_index;    ///< 各 FACET での vi の数を格納した配列
    unsigned int*   facet_vertex;   ///< 各 FACET での vv (vn, vu) の数を格納した配列

    unsigned int*   vi;             ///< インデックス (shell_indexes  個)
    Vector<float>*  vv;             ///< 頂点座標     (shell_vertexes 個)
    Vector<float>*  vn;             ///< 法線ベクトル (shell_vertexes 個)
    UVMap<float>*   vu;             ///< UVマップ     (shell_vertexes 個)
    Vector4<short unsigned>* vj;    ///< 重み付けされたジョイント (shell_vertexes 個)
    Vector4<float>*          vw;    ///< ジョイントの重み (shell_vertexes 個)
    unsigned int    num_joints;     ///< この SHELL のジョイントの数 (vm の行列の数)．ジョイントを持たない場合は 0
    float*          vm;             ///< Inverse Bind Matrix (num_joints x 16 個)

    GLTFShellNode* next;            ///< 次の SHELL ノードへのポインタ

public:
    void   init(void);   ///< 初期値を設定する．持っている領域は解放しない
    void   free(void);   ///< 持っている配列を解放する
    void   delete_next(void);       ///< 次の SHELLノードを再帰的に呼び出して削除する
};



//////////////////////////////////////////////////////////////////////////////////////////
//
/**
 glTF のスケルトンのジョイント．closeSolid() でノードとして出力する．
*/
struct  GLTFSkeletonJoint
{
    std::string name;           ///< ジョイントの名前．joints_list と同じく " が付く．例："\"mPelvis\""
    std::string parent;         ///< 統合した階層での親ジョイントの名前 (registerSkinJoints())．分からない場合は空
    double      mtx[4][4];      ///< バインド時のジョイントの行列（Armature 空間）
    double      inv[4][4];      ///< mtx の逆行列
    int         node;           ///< ノード番号．closeSolid() で決まる
};


/**
 glTF のスケルトン．
 同じ骨格にリグされた SHELL は，ジョイントを名前で統合して同じスケルトンを使う（バインド空間の単位や向きが違っても良い）．
 共通するジョイントが無い SHELL と，共通するジョイントのバインド時の行列や階層が整合しない SHELL は別のスケルトンを使う．詳細は GLTFData::registerSkinJoints() を参照．
*/
struct  GLTFSkeleton
{
    double      armature[4][4];         ///< Armature ノードの行列（Root 空間）
    double      inv_armature[4][4];     ///< armature の逆行列
    std::vector<GLTFSkeletonJoint> joints;
    std::vector<std::vector<int> > view_joints;     ///< このスケルトンを使う SHELL 毎の，SHELL のジョイントのスケルトン内のインデックス
    std::vector<std::vector<int> > view_parents;    ///< 同じく，SHELL での親のスケルトン内のインデックス (無い場合は -1)．階層の統合に使う
    int         tmpl;                   ///< 正規の階層 (GLTFData::joints_templates のインデックス)．不明な場合は -1

    GLTFSkeleton(void) { tmpl = -1; for (int i=0; i<4; i++) for (int j=0; j<4; j++) armature[i][j] = inv_armature[i][j] = (i==j) ? 1.0 : 0.0;}
};


/**
 正規のジョイントの階層（間引く前のジョイントのテンプレートの木）．GLTFData::setJointsHierarchy() で設定する (FBXJointsTemplate と同じ)．
*/
struct  GLTFJointsTemplate
{
    std::vector<std::string> names; ///< ジョイントの名前（joints_list と同じく " が付く）
    std::vector<int>         parent;///< 親のインデックス．根は -1
};


/**
 skin とスケルトンの対応
*/
struct  GLTFSkinJoints
{
    tJson*      skin;           ///< skins の要素
    int         skeleton;       ///< GLTFData::skeletons のインデックス
    std::vector<int> joints;    ///< skin の joints の順番 (joints_list の順番) に並べた，スケルトン内のジョイントのインデックス
};



//////////////////////////////////////////////////////////////////////////////////////////
//
/**
 GLTFデータ
 GLTF のデータを格納するクラス 

 setEngine() などで設定した後，addShell() で SHELL を追加し，closeSolid() の後に outputFile() で出力する．
*/
class  GLTFData
{
public:
    GLTFData(void) { this->init();}
    virtual ~GLTFData(void);

public:
    Buffer  gltf_name;   ///< シーンの名前．空の場合は，最初の SHELL の data_name（無ければ "Object"）になる
    Buffer  alt_name;
    bool    phantom_out;   ///< 最後に追加した SHELL がコライダーを使用しない場合は true
    bool    no_offset;   ///< true: 最初の SHELL の位置を center に入れ，原点に移動して出力する．既定は false

    int     bin_mode;           ///< JBXL_GLTF_BIN_AOS or JBXL_GLTF_BIN_SOA
    bool    bin_seq;            ///< binデータを逐次的に作成．false の場合，createShellGeoData() で一度に binデータを生成．

    bool    glb_out;            ///< glb ファイルを出力．
    bool    tree_alpha_mask;    ///< 木（Kind 'T'）のマテリアルを BLEND に固定せず，アルファモードが MASKING なら MASK で出力する．既定は false

    bool    forUnity;   ///< Unity 用の出力．setEngine() で設定する
    bool    forUE;   ///< Unreal Engine 用の出力．setEngine() で設定する
    int     engine;   ///< 出力先の 3Dエンジン (JBXL_3D_ENGINE_...)．setEngine() で設定する．既定は JBXL_3D_ENGINE_UNITY

    bool    has_joints;   ///< 処理中の SHELL がジョイントを持つか
    bool    has_skeleton_node;   ///< スケルトンのノードを出力したか．closeSolid() で true になる
    tList*  joints_list;   ///< ジョイントの連結情報．所有する．addShell() を参照

    tList*  image_list;   ///< 登録した画像のファイル名のリスト
    tList*  material_list;   ///< 登録したマテリアルの名前のリスト

    Vector<double>       center;   ///< no_offset が true の場合の，元の位置
    AffineTrans<double>  affineRoot;   ///< Root ノードの行列．平行移動だけを持つ

    Buffer  bin_buffer;   ///< 出力する BIN のデータ
    unsigned int bin_offset;   ///< bufferViews に次に割り当てる，BIN 内の位置 (Byte)
    //
    //Buffer  matrix_buffer;
    //unsigned int matrix_offset;

    // counter
    unsigned int  shell_no;                 ///< shell の通し番号（addShellが呼ばれた回数）
    unsigned int  node_no;                  ///< nodes の要素（node）の通し番号
    unsigned int  mesh_no;                  ///< meshes の要素（mesh）の通し番号
    unsigned int  mesh_prim_no;             ///< meshe の primitive 要素の通し番号
    unsigned int  skin_no;                  ///< skins の要素（skin）の通し番号
    unsigned int  view_no;                  ///< bufferViews の要素（bufferView）の通し番号
    unsigned int  accessor_no;              ///< accessors の要素（accessor）の通し番号
    unsigned int  material_no;              ///< materials の要素（material）の通し番号
    unsigned int  image_no;                 ///< images の要素（image）の通し番号． material.index -> texture.source -> image

    unsigned int  num_joints;   ///< 処理中の SHELL のジョイントの数
    unsigned int  node_offset;
    unsigned int  joint_offset;

    tJson*  json_data;   ///< glTF の JSON 全体．以下の要素はこの中への参照
    tJson*  scenes;
    tJson*  scenes_name;
    tJson*  scenes_nodes;
    tJson*  nodes;
    tJson*  meshes;
    tJson*  skins;
    tJson*  buffers;
    tJson*  buffviews;
    tJson*  accessors;
    tJson*  materials;
    tJson*  textures;
    tJson*  images;

    tJson*  nodes_children;   ///< Root ノードの children への参照

    GLTFShellNode* shellNode;   // 

    bool    data_error;         ///< addShell() 等でデータの不整合 (ジョイント数や順序，サイズ) や確保失敗を検出した．outputFile() は出力しない．init() で false に戻る

    std::vector<GLTFSkeleton>   skeletons;      ///< スケルトン．closeSolid() でノードを出力する
    std::vector<GLTFJointsTemplate> joints_templates;   ///< setJointsHierarchy() で設定された正規の階層
    int     joints_template_no;                 ///< 以後の addShell() で使う joints_templates のインデックス．不明な場合は -1
    std::vector<GLTFSkinJoints> skin_joints;    ///< 各 skin とスケルトンの対応
    GLTFSkinJoints              shell_skin;     ///< addShell() 中の SHELL のスケルトンとの対応．addSkins() で skin_joints に追加される

public:
    void    init(void);   ///< 初期値を設定する．持っている領域は解放しない
    void    free(void);   ///< 持っているデータを全て解放する
    void    initGLTF(void);   ///< glTF の JSON の骨組み（asset，scenes，nodes など）を作る．init() から呼ばれる

    void    setUnity(bool b) { this->forUnity = b;}   ///< Unity 用の出力にするかのフラグだけを変える．通常は setEngine() を使う
    void    setUE(bool b)    { this->forUE    = b;}   ///< Unreal Engine 用の出力にするかのフラグだけを変える．通常は setEngine() を使う
    void    setEngine(int);   ///< 出力先の 3Dエンジンを設定する．JBXL_3D_ENGINE_UNITY，JBXL_3D_ENGINE_UE など

    void    addShell(MeshObjectData* meshdata, bool collider, SkinJointData* skin_joint=NULL, tList* joints_info=NULL);
    bool    hasDataError(void) { return data_error;}     ///< 出力を中止するエラーが発生したか
    bool    checkSkinJoints(SkinJointData* skin_joint);
    bool    checkShellSize(MeshFacetNode* facet, int* shell_indexes, int* shell_vertexes);
    int     fillEmptyWeights(MeshFacetNode* facet);     ///< 0: 正常，1: SHELL に重みを持つ頂点が無い，負数: エラー

    void    addScenes(void);   ///< 最初の SHELL の場合だけ，シーンの名前と Root ノードを設定する
    void    addRootNode(AffineTrans<double>* affine);   ///< Root ノードを追加する．affine は平行移動だけを使い，変更しない．NULL の場合は行列を出力しない
    bool    setJointsHierarchy(tList* hierarchy);
    bool    registerSkinJoints(SkinJointData* skin_joint, AffineTrans<double>* affine);   ///< SHELL のジョイントをスケルトンに登録する．失敗した場合は false
    void    addSkeletonNodes(void);   ///< スケルトン毎に Armature とジョイントのノードを出力する．closeSolid() から呼ばれる
    void    addNodes(AffineTrans<double>* affine);   ///< 処理中の SHELL のノードを Root の下に追加する．affine は SHELL の変換．NULL の場合は単位変換

    void    addTextures(MeshFacetNode* facet);   ///< facet 以降のテクスチャを images と textures に追加する．同じ名前の画像は 1回だけ
    void    addMeshes(MeshFacetNode* facet);   ///< facet 以降の各 FACET を，プリミティブとして meshes に追加する
    void    addSkins(void);   ///< ジョイントを持つ SHELL の場合に，skins に要素を追加する
    void    addMaterials(MeshFacetNode* facet);   ///< facet 以降のマテリアルを materials に追加する．同じ名前のマテリアルは 1回だけ
    void    addMaterialParameters(tJson* pbr, MeshFacetNode* facet, int tex_no=-1);

    void    closeSolid(void);   ///< 全ての SHELL を加えた後，ファイルに出力する前に呼ぶ．スケルトンのノードなどを仕上げる

    // Affine Transfer
    AffineTrans<double> getAffineBaseTrans4Engine(void);
    void    execAffineUVMap(MeshFacetNode* facet, AffineTrans<double>* affine);

    // AoS
    void    addBufferViewsAoS(MeshFacetNode* facet);
    void    addAccessorsAoS(MeshFacetNode* facet);
    void    createBinDataSeqAoS(MeshFacetNode* facet, int shell_indexes, int shell_vertexes);

    // SoA
    void    addBufferViewsSoA(MeshFacetNode* facet);
    void    addAccessorsSoA(MeshFacetNode* facet);
    void    createBinDataSeqSoA(MeshFacetNode* facet, int shell_indexes, int shell_vertexes);

    // create bin data at onece
    void    createShellGeometryData(MeshFacetNode* facet, int shell_indexes, int shell_vertexes, SkinJointData* skin_joint=NULL, AffineTrans<double>* ue_trans=NULL);
    void    createBinDataAoS(void);
    void    createBinDataSoA(void);

    // IBM
    void    addBufferViewsIBM(void);   ///< Inverse Bind Matrix の bufferView を追加する
    void    addAccessorsIBM(void);   ///< Inverse Bind Matrix の accessor を追加する
    void    createBinDataIBM(SkinJointData* skin_joint, AffineTrans<double>* ue_trans=NULL);   ///< joints_list の順に，Inverse Bind Matrix を BIN のデータに追加する．ue_trans は Unreal Engine 用の出力の時だけ使う

    // output
    bool    outputFile (const char* fn, const char* out_dirn, const char* tex_dirn, const char* bin_dirn);    ///< 失敗した場合は false
    bool    output_gltf(char* fn, char* out_dirn, char* tex_dirn, char* bin_dirn);
    bool    output_glb (char* fn, char* out_dirn, char* tex_dirn, char* bin_dirn);
    void    convertJson_TexturePath(char* tex_dirn);   ///< images の uri の前に，テクスチャのディレクトリ tex_dirn を付ける．NULL なら何もしない

    gltfFacetMinMax getFacetMinMax(MeshFacetNode* facet);   ///< FACET の頂点座標の最小値と最大値を求める
    bool    addAccessorPositionMinMax(int view, unsigned int offset, int count, gltfFacetMinMax& mm);

    // GLB
    uDWord  convertJson_gltf2glb(glbTextureInfo* tex_info);
    glbTextureInfo*  getGLBTextureInfo(const char* tex_dirn);   ///< 埋め込むテクスチャのリストを作る．無いファイルは含めない．要 freeGLBTextureInfo()．失敗した場合は NULL で，data_error が true になる
    void    freeGLBTextureInfo(glbTextureInfo* tex_info);   ///< getGLBTextureInfo() のリストを解放する

private:
    // スケルトンの統合 (registerSkinJoints() の内部処理)．登録の途中の状態 (shell_skin 等) に依存するので外部からは呼ばない
    bool    mergeSkeletons(int a, int b);
    /// SHELL の頂点，法線，UV が float で出力できる (有限で FLT_MAX 以下) か
    bool    checkShellFloat(MeshFacetNode* facet);
};


/// new した GLTFData を解放する．呼び出し側のポインタは NULL にならない．
inline void  freeGLTFData(GLTFData* gltf) { if(gltf!=NULL) { gltf->free(); delete gltf; gltf=NULL;} }


}

#endif
