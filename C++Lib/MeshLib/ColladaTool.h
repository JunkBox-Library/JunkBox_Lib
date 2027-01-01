#ifndef  __JBXL_CPP_COLLADA_TOOL_H_
#define  __JBXL_CPP_COLLADA_TOOL_H_

/**
@brief    メッシュデータを COLLADA (.dae) 形式で出力するクラス ColladaXML の宣言
@file     ColladaTool.h
*/

#include  "tools++.h"
#include  "txml.h"

#include  "TriBrep.h"
#include  "Rotation.h"
#include  "ContourBaseData.h"
#include  "MaterialParam.h"
#include  "MeshObjectData.h"


namespace jbxl {


#define  COLLADA_STR_AUTHOR     "JBXL Collada Tool Library (C) 2014-2026 by Fumi.Iseki and Austin Tate"
#define  COLLADA_STR_XMLNS      "http://www.collada.org/2005/11/COLLADASchema"
#define  COLLADA_STR_TOOL       "JunkBox_Lib++ (https://github.com/JunkBox-Library)"
#define  COLLADA_STR_VER        "1.6.0"

//
#define  COLLADA_X_UP           0   ///< X軸が上
#define  COLLADA_Y_UP           1   ///< Y軸が上
#define  COLLADA_Z_UP           2   ///< Z軸が上

#define  JBXL_COLLADA_REAL_PREC  9      ///< DAE に書く実数の有効桁数（float の値を元に戻せる桁数）


/////////////////////////////////////////////////////////////////////////////////////////////////////////
// ColladaXML.  XML for Collada Data
//

/**
 COLLADA (DAE) 形式のデータを XML のツリーで作成し，ファイルに出力するクラス．
 addShell() で SHELL を追加し，closeSolid() の後に出力する．
*/
class  ColladaXML
{
public:
    ColladaXML(double meter=1.0, int axis=COLLADA_Z_UP, const char* ver=NULL) { init(meter, axis, ver);}   ///< init() を呼ぶ
    ColladaXML(float  meter,     int axis=COLLADA_Z_UP, const char* ver=NULL) { init(meter, axis, ver);}   ///< init() を呼ぶ
    virtual ~ColladaXML(void);

public:
    void    init (double meter=1.0, int axis=COLLADA_Z_UP, const char* ver=NULL);
    void    init (float  meter,     int axis=COLLADA_Z_UP, const char* ver=NULL) { init((double)meter, axis, ver); }   ///< double 版と同じ
    void    clear(double meter=1.0, int axis=COLLADA_Z_UP, const char* ver=NULL);
    void    clear(float  meter,     int axis=COLLADA_Z_UP, const char* ver=NULL) { clear((double)meter, axis, ver); }   ///< double 版と同じ
    void    free (void);   ///< XML とアフィン変換を解放する

    bool    outputFile(const char* fn, const char* path=NULL, int mode=XML_SPACE_FORMAT);   ///< 失敗した場合は false
    bool    output_dae (FILE* fp, int mode=XML_SPACE_FORMAT);   ///< XML を fp に書く．XML を作れない場合と書き込みに失敗した場合は false
    void    output_tree(FILE* fp) { print_xml_tree(fp, xml_tag, "    ");}   ///< XML のツリーの構造を fp に表示する．確認用

public:
    void    initCollada(double meter, int axis, const char* ver);   ///< COLLADA の基本の要素を作る．init() から呼ばれる．引数は init() と同じ
    void    initCollada(float  meter, int axis, const char* ver) { initCollada((double)meter, axis, ver); }   ///< double 版と同じ
    void    addShell(MeshObjectData* shelldata, bool collider, SkinJointData* skin_joint=NULL, tXML* joints_template=NULL);

    char*   addGeometry(MeshObjectData* shelldata);
    char*   addController(const char* geometry_id, MeshObjectData* shelldata, SkinJointData* skin_joint);
    void    addScene(const char* geometry_id, char* controll_id, MeshObjectData* shelldata, bool collider, SkinJointData* skin_joint);

    char*   addVertexSource(tXML* tag, MeshObjectData* shelldata);
    char*   addNormalSource(tXML* tag, MeshObjectData* shelldata);
    char*   addTexcrdSource(tXML* tag, MeshObjectData* shelldata);   ///< UVマップの source 要素を tag に追加する．戻り値は "#" の付いた ID で，要 %free()（C の関数）．引数が NULL の場合は NULL
    char*   addWeightSource(tXML* tag, MeshObjectData* shelldata, Vector<int>* weight_index, int num_joints);

    char*   addVerticesPos (tXML* mesh_tag, const char* position_id);   ///< vertices 要素を mesh_tag に追加する．戻り値は "#" の付いた ID で，要 %free()（C の関数）．引数が NULL の場合は NULL

    void    addSimpleTechniqueAccessor(tXML* source_tag, const char* source_array_id, int count, int stride, const char* name, const char* type);   ///< param が 1つの accessor を，source_tag に追加する
    void    addPosTechniqueAccessor(tXML* source_tag, const char* source_array_id, int count);   ///< X, Y, Z（float）の accessor を，source_tag に追加する
    void    addMapTechniqueAccessor(tXML* source_tag, const char* source_array_id, int count);   ///< S, T（float）の accessor を，source_tag に追加する

    void    addPolylists(tXML* mesh_tag, MeshObjectData* shelldata, const char* vertex_id, const char* normal_id=NULL, const char* texcrd_id=NULL);   ///< FACET 毎に polylist 要素を追加する．必要なマテリアルも登録する．normal_id, texcrd_id は NULL でも可
    char*   addImage(const char* filename);
    char*   addMaterial(const char* material);
    tXML*   addEffect(const char* material_url, const char* file_id, MaterialParam param);
    void    addExtraBumpmap(tXML* effect_tag, const char* bump_id);   ///< effect の profile 要素にバンプマップの情報を追加する．bump_id は addImage() の戻り値

    void    closeSolid(void);   ///< 全ての SHELL を加えた後，ファイルに出力する前に呼ぶ．使用しないジョイントを削除する
    void    deleteJoint(tXML* delete_tag);   ///< ジョイントの node 要素を，matrix と extra と共に取り除く．子のジョイントは残す

    bool    existSameID(tXML* top, const char* tag, const char* id);   ///< top の下の要素 tag に，属性 id の値が id のものがあるか

    void    setBlankTexture(const char* name) { if(name!=NULL) blank_texture = make_Buffer_bystr(name);}   ///< 空白のテクスチャとみなす名前を設定する．設定は 1回だけ（前の名前は解放しない）
    bool    isBlankTexture (const char* name);   ///< name の先頭が，setBlankTexture() で設定した名前と同じか．大文字と小文字は区別しない

    void    setJointLocationMatrix(void);
    bool    hasPelvisJoint(SkinJointData* skin_joint);
    void    deleteNousedJoints(tXML* delete_tag);   ///< matrix が空（使用していない）ジョイントを，delete_tag の下から取り除く
    void    deleteListJoints(tXML* top_tag, tList* joints_name);

    bool    hasXmlError(void) { return xml_error;}   ///< XML の構築（ノードや属性の追加）に失敗したか

private:
    /// XML 構築関数の戻り値を確認する．NULL（失敗）なら xml_error を立てる．
    tXML*   checkXml(tXML* xml) { if (xml==NULL) xml_error = true; return xml;}
    /// 文字列の Buffer の作成の結果を確認する．失敗（buf==NULL）なら xml_error を立てる（ID 等が欠けた DAE を出力しない）．
    bool    checkBuf(const Buffer& buf) { if (buf.buf==NULL) xml_error = true; return buf.buf!=NULL;}
    /// 文字列の連結 (cat_Buffer()，cat_s2Buffer() 等) の戻り値を確認する．負（失敗）なら xml_error を立てる．
    int     checkCat(int ret) { if (ret<0) xml_error = true; return ret;}
    /// コンテントの領域を追加する (add_xml_content_area())．len が正で追加できなかった場合は xml_error を立てる．
    bool    contentArea(tXML* xml, int len) { if (add_xml_content_area(xml, len)) return true; if (len>0) xml_error = true; return false;}
    /// 出力する数値を文字列にする (dtostr() と同じ書式)．有限でない値は xml_error を立てる (DAE を出力しない)．
    char*   numToStr(double v);

public:
    tXML*   xml_tag;   ///< XML 全体．所有する．以下の要素はこの中への参照
    //
    tXML*   collada_tag;
    tXML*   asset_tag;
    tXML*   contributor_tag;
    tXML*   author_tag;
    tXML*   authoring_tool_tag;
    tXML*   created_tag;
    tXML*   modified_tag;
    tXML*   unit_tag;
    tXML*   up_axis_tag;

    tXML*   library_images_tag;
    tXML*   library_effects_tag;
    tXML*   library_materials_tag;
    tXML*   library_geometries_tag;
    tXML*   library_controllers_tag;
    tXML*   library_physics_scenes_tag;
    tXML*   library_physics_models_tag;
    tXML*   library_visual_scenes_tag;

    tXML*   instance_physics_model_tag;

    tXML*   visual_scene_tag;
    tXML*   physics_scene_tag;
    tXML*   physics_model_tag;

    tXML*   scene_tag;
    tXML*   instance_visual_scene_tag;
    tXML*   instance_physics_scene_tag;

public:
    AffineTrans<double>* affineTrans;   ///< 最初の SHELL の位置．所有する．no_offset が true の場合はこの位置を原点にする
    AffineTrans<double>  affineSkeleton;   ///< ジョイントから実際の配置への変換

    tXML*   joints_template_tag;   ///< ジョイントのテンプレート．addShell() で渡されたもの
    bool    added_joints_xml;   ///< joints_template_tag を出力用の XML に組み込んだか
    bool    has_joints;   ///< 処理中の SHELL がジョイントを持つか
    bool    no_offset;   ///< true: 最初の SHELL の位置を原点に移動して出力する．既定は false
    bool    phantom_out;
    Buffer  blank_texture;
    bool    xml_error;          ///< XML の構築（スキンの重みの補完，有限でない数値，逆行列を含む）に失敗した．outputFile() は出力しない．init(), clear() で false に戻る

// for Unity
public:
    bool    forUnity5;   ///< true: Unity 5 用に，テクスチャがある場合も色を出力する．既定は false
    bool    forUnity;   ///< true: Unity 用に，値が 0 の色と，小さすぎるアルファ値を補正する．既定は true
    void    addCenterObject(void);
    void    addCenterScene(void);
};


/// new した ColladaXML を解放し，ポインタを NULL にする．
inline void  freeColladaXML(ColladaXML*& dae) { if(dae!=NULL) { dae->free(); delete dae; dae=NULL;} }


}       // namespace

#endif

