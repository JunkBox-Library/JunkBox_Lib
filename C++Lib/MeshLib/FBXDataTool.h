#ifndef  __JBXL_CPP_FBX_TOOL_H_
#define  __JBXL_CPP_FBX_TOOL_H_

/**
  FBX ファイル用ツール

  FBX 7.4 のバイナリ形式のファイルを出力する（Autodesk FBX SDK は使用しない）．
  形状（頂点，法線，UV，インデックス），マテリアル（拡散色，不透明度，発光色）及び拡散テクスチャ（外部ファイルの参照）を出力する．
  ジョイント（スキン）は未対応．
*/

#include  <vector>
#include  <string>

#include  "tools++.h"
#include  "txml.h"

#include  "TriBrep.h"
#include  "Rotation.h"
#include  "ContourBaseData.h"
#include  "MaterialParam.h"
#include  "MeshObjectData.h"


namespace jbxl {


#define  FBXDATATOOL_STR_TOOL       "Created by FBXDataTool in the JunkBox_Lib++ (https://github.com/JunkBox-Library)"
#define  FBXDATATOOL_STR_AUTHOR     "JBXL FBX Data Tool Library (C) 2026 by Fumi.Iseki"
#define  FBXDATATOOL_STR_VER        "version 1.1.0, 29 Dec. 2026"
#define  FBXDATATOOL_VERSION        7400        ///< FBX のバージョン (7.4．ノードのオフセットは 32bit)

// FBXData::output_error の値（outputFile() の失敗の理由）
#define  FBXDATA_ERR_NONE           0           ///< エラー無し（形状が無くて出力しなかった場合も含む）
#define  FBXDATA_ERR_DATA           1           ///< addShell() で SHELL を追加できなかった（メモリ不足等）
#define  FBXDATA_ERR_SIZE           2           ///< データが FBX 7.4 の上限（ファイル 4GB，32bit の各フィールド）を越える
#define  FBXDATA_ERR_MEMORY         3           ///< 出力データを作成中のメモリ不足
#define  FBXDATA_ERR_OPEN           4           ///< ファイルを開けない
#define  FBXDATA_ERR_WRITE          5           ///< 書き込みエラー
#define  FBXDATA_ERR_CLOSE          6           ///< ファイルを閉じる際のエラー
#define  FBXDATA_ERR_RENAME         7           ///< 一時ファイルを出力ファイルに置き換えられない（置き換える既存のファイルの許可属性を設定できない場合を含む）


/// FBX 出力用の FACET データ（ワールド座標）
class  FBXFacetData
{
public:
    std::string material;           ///< マテリアル ID（MeshFacetNode::material_id）
    bool        has_material;       ///< 以下のマテリアルの値が有効か（same_material の FACET は false）
    std::string texture;            ///< 拡散テクスチャのファイル名（無い場合は空）
    double      color[4];           ///< 拡散色 (RGBA)
    double      glow;               ///< 発光
    double      shininess;          ///< 輝き
    bool        tex_alpha;          ///< テクスチャのアルファを使うか

    std::vector<double> vertex;     ///< 頂点の座標 (x,y,z の並び)
    std::vector<double> normal;     ///< 法線 (x,y,z の並び)
    std::vector<double> uvmap;      ///< UV (u,v の並び)
    std::vector<int>    index;      ///< 三角形の頂点のインデックス
};


/// FBX 出力用の SHELL データ
class  FBXShellData
{
public:
    std::string name;
    bool        collider;
    AffineTrans<double>* affine;    ///< SHELL の変換（execAffineTrans() で頂点に適用して解放する）
    std::vector<FBXFacetData> facets;

    FBXShellData(void) { collider = false; affine = NULL;}
};


//////////////////////////////////////////////////////////////////////////////////////////
//

/**
*/
class  FBXData
{
public:
    FBXData(void) { this->init();}
    virtual ~FBXData(void);

public:
    Buffer  fbx_name;
    bool    phantom_out;
    bool    no_offset;

    bool    forUnity;
    bool    forUE;
    int     engine;

    bool    has_joints;
    tList*  joints_list;

    AffineTrans<double>* affineTrans;
    AffineTrans<double>  skeleton;

    std::vector<FBXShellData> shells;   ///< 出力する SHELL のデータ
    bool    affine_done;                ///< execAffineTrans() が正常に終わったか
    bool    data_error;                 ///< addShell() で SHELL を追加できなかった，または execAffineTrans() が失敗した（outputFile() は出力せずに false を返す）
    int     output_error;               ///< 失敗の理由 (FBXDATA_ERR_*)．data_error の場合はその理由，それ以外は最後の outputFile() の結果

public:
    void    init(void); 
    void    free(void); 

    void    setUnity(bool b) { this->forUnity = b;}
    void    setUE(bool b)    { this->forUE    = b;}
    void    setEngine(int);

    /// a の独立した複製を保持する．a が現在の affineTrans 自身（または行列を共有するもの）でもよい．
    void    setAffineTrans (AffineTrans<double> a) { replaceAffineTrans(affineTrans, a);}
    void    delAffineTrans (void) { freeAffineTrans(this->affineTrans);}
    Vector<double> execAffineTrans(void);
    Vector<double> exec_affine_trans(void);     ///< execAffineTrans() の本体 (例外を投げる．直接呼ばないこと)

    void    addShell(MeshObjectData* meshdata, bool collider, SkinJointData* joints_data=NULL, tList* joints_template=NULL);
    void    closeSolid(void) {}

    //void    outputFile(const char* fn, const char* out_dirn, const char* ptm_dirn, const char* tex_dirn, const char* bin_dirn);
    bool    outputFile(const char* fn, const char* out_dirn, const char* tex_dirn, const char* bin_dirn);
    bool    output_fbx(FILE* fp, const char* tex_dirn);
};


inline void  freeFBXData(FBXData* fbx) { if(fbx!=NULL) { fbx->free(); delete fbx; fbx=NULL;} }


}

#endif
