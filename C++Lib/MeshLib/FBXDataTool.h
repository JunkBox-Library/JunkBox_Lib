#ifndef  __JBXL_CPP_FBX_TOOL_H_
#define  __JBXL_CPP_FBX_TOOL_H_

/**
@brief    メッシュデータを FBX 形式で出力するクラス FBXData と，面，骨格，形状のデータのクラスの宣言
@file     FBXDataTool.h

  FBX ファイル用ツール

  FBX 7.4 のバイナリ形式のファイルを出力する（Autodesk FBX SDK は使用しない）．
  形状（頂点，法線，UV，インデックス），マテリアル（拡散色，不透明度，発光色）及び拡散テクスチャ（外部ファイルの参照）を出力する．
  <code>\--joint</code> の場合は，リグ付きメッシュのスケルトン（LimbNode）とスキン（Deformer の Skin と Cluster，BindPose）を出力する．
  アニメーションは出力しない．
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
#define  FBXDATATOOL_STR_VER        "version 1.2.0, 29 Dec. 2026"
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

    // スキンの重み（スキンを持つ SHELL の場合だけ）．頂点 i の重みは wjoint[k], wvalue[k] (wstart[i] <= k < wstart[i+1])．
    // wjoint は SHELL のジョイント（FBXShellData::joints）の番号，wvalue は合計が 1 になるように正規化した値
    std::vector<int>    wstart;     ///< 要素数は頂点数 + 1
    std::vector<int>    wjoint;
    std::vector<double> wvalue;
};


/// FBX 出力用のスケルトンのジョイント
struct  FBXSkeletonJoint
{
    std::string name;               ///< ジョイントの名前（joints_list と同じく " が付く．例："\"mPelvis\""）
    std::string parent;             ///< 統合した階層での親ジョイントの名前 (_fbx_merge_hierarchy())．無い場合は空 (Armature の子)．
                                    ///< _fbx_get_shell_joints() の結果では SHELL の joints_list での親
    double      mtx[4][4];          ///< バインド時のジョイントの行列（Armature 空間）
    double      inv[4][4];          ///< mtx の逆行列
};


/**
 SHELL から見たスケルトンの階層．joints_list の親は，テンプレートの木で選ばれた (joints_list にある) 最も近い祖先なので，
 SHELL 毎に見える親が違う場合がある (途中のジョイントが省略された場合)．
*/
struct  FBXSkeletonView
{
    std::vector<int> joints;        ///< SHELL のジョイントの，スケルトン内のインデックス
    std::vector<int> parent;        ///< 各ジョイントの SHELL での親の，スケルトン内のインデックス．無い場合は -1
};


/**
 FBX 出力用のスケルトン．GLTFSkeleton と同じ方法で，同じ骨格にリグされた SHELL のジョイントを名前で統合する．
 階層は，全ての SHELL の階層 (views) と矛盾しない一つの木に統合する．詳細は _fbx_register_skin() と _fbx_merge_hierarchy() を参照．
*/
struct  FBXSkeleton
{
    double      armature[4][4];     ///< Armature の行列（ワールド座標．execAffineTrans() の後は中心を引いた座標）
    std::vector<FBXSkeletonJoint> joints;
    std::vector<FBXSkeletonView>  views;    ///< このスケルトンを使う SHELL 毎の階層
    int         tmpl;               ///< 正規の階層 (FBXData::joints_templates のインデックス)．不明な場合は -1

    FBXSkeleton(void) { tmpl = -1; for (int i=0; i<4; i++) for (int j=0; j<4; j++) armature[i][j] = (i==j) ? 1.0 : 0.0;}
};


/**
 正規のジョイントの階層（間引く前のジョイントのテンプレートの木）．FBXData::setJointsHierarchy() で設定する．
 SHELL の joints_list はこの木を SHELL のジョイントに制限したもの（親は最も近い祖先）なので，スケルトンの階層は，
 スケルトンのジョイントの集合でのこの木の最も近い祖先を親にする．
*/
struct  FBXJointsTemplate
{
    std::vector<std::string> names; ///< ジョイントの名前（joints_list と同じく " が付く）
    std::vector<int>         parent;///< 親のインデックス．根は -1
};


/// FBX 出力用の SHELL データ
class  FBXShellData
{
public:
    std::string name;
    bool        collider;
    AffineTrans<double>* affine;    ///< SHELL の変換（execAffineTrans() で頂点に適用して解放する）
    std::vector<FBXFacetData> facets;

    int         skeleton;           ///< スキンを持つ場合は FBXData::skeletons のインデックス．持たない場合は -1
    std::vector<int> joints;        ///< SHELL のジョイント（joints_list の順番）の，スケルトン内のインデックス
    double      skin[4][4];         ///< スキンを持つ場合の頂点の変換 (Armature * X * bind_shape)．affine の代わりに使う

    FBXShellData(void) { collider = false; affine = NULL; skeleton = -1;
                         for (int i=0; i<4; i++) for (int j=0; j<4; j++) skin[i][j] = (i==j) ? 1.0 : 0.0;}
};


//////////////////////////////////////////////////////////////////////////////////////////
//

/**
 FBX データを作成し，ファイルに出力するクラス．
 addShell() で SHELL を追加し，execAffineTrans() の後に outputFile() で出力する．失敗の理由は output_error に入る．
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

    bool    has_joints;                 ///< スキンを持つ SHELL がある
    tList*  joints_list;                ///< 未使用（互換性のため．addShell() に渡されたリストは addShell() の中で解放する）

    AffineTrans<double>* affineTrans;
    AffineTrans<double>  skeleton;

    std::vector<FBXShellData> shells;   ///< 出力する SHELL のデータ
    std::vector<FBXSkeleton>  skeletons;///< スケルトン（<code>\--joint</code> の場合）
    std::vector<FBXJointsTemplate> joints_templates;    ///< setJointsHierarchy() で設定された正規の階層
    int     joints_template_no;         ///< 以後の addShell() で使う joints_templates のインデックス．不明な場合は -1
    bool    affine_done;                ///< execAffineTrans() が正常に終わったか
    bool    data_error;                 ///< addShell() で SHELL を追加できなかった，または execAffineTrans() が失敗した（outputFile() は出力せずに false を返す）
    int     output_error;               ///< 失敗の理由 (FBXDATA_ERR_*)．data_error の場合はその理由，それ以外は最後の outputFile() の結果

public:
    void    init(void);   ///< 初期値を設定する
    void    free(void);   ///< 持っているデータを全て解放する

    void    setUnity(bool b) { this->forUnity = b;}   ///< Unity 用の出力にするかのフラグだけを変える．通常は setEngine() を使う
    void    setUE(bool b)    { this->forUE    = b;}   ///< Unreal Engine 用の出力にするかのフラグだけを変える．通常は setEngine() を使う
    void    setEngine(int);   ///< 出力先の 3Dエンジンを設定する．JBXL_3D_ENGINE_UNITY，JBXL_3D_ENGINE_UE など

    /// a の独立した複製を保持する．a が現在の affineTrans 自身（または行列を共有するもの）でもよい．
    void    setAffineTrans (AffineTrans<double> a) { replaceAffineTrans(affineTrans, a);}
    void    delAffineTrans (void) { freeAffineTrans(this->affineTrans);}   ///< アフィン変換を解放する
    Vector<double> execAffineTrans(void);
    Vector<double> exec_affine_trans(void);     ///< execAffineTrans() の本体 (例外を投げる．直接呼ばないこと)

    bool    setJointsHierarchy(tList* hierarchy);
    void    addShell(MeshObjectData* meshdata, bool collider, SkinJointData* joints_data=NULL, tList* joints_template=NULL);
    void    closeSolid(void) {}   ///< 何もしない．他の形式と呼び出し方を揃えるための関数

    //void    outputFile(const char* fn, const char* out_dirn, const char* ptm_dirn, const char* tex_dirn, const char* bin_dirn);
    bool    outputFile(const char* fn, const char* out_dirn, const char* tex_dirn, const char* bin_dirn);
    bool    output_fbx(FILE* fp, const char* tex_dirn);
};


/// FBXData を解放する．ポインタは値渡しなので，呼び出し側の変数は NULL にならない．解放後は自分で NULL にすること．
inline void  freeFBXData(FBXData* fbx) { if(fbx!=NULL) { fbx->free(); delete fbx; fbx=NULL;} }


}

#endif
