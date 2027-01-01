#ifndef  __JBXL_CPP_OBJ_TOOL_H_
#define  __JBXL_CPP_OBJ_TOOL_H_

/**
@brief    メッシュデータを Wavefront OBJ 形式で出力するクラス OBJData と，面の形状・マテリアルのリストのクラスの宣言
@file     OBJDataTool.h

  Wavefront OBJ ファイル用ツール

*/

#include  "tools++.h"
#include  "txml.h"

#include  "TriBrep.h"
#include  "Rotation.h"
#include  "ContourBaseData.h"
#include  "MaterialParam.h"
#include  "MeshObjectData.h"

#include  <list>


namespace jbxl {


#define  OBJDATATOOL_STR_OBJFL      "OBJ File"
#define  OBJDATATOOL_STR_MTLFL      "MTL File"
#define  OBJDATATOOL_STR_TOOL       "Created by CBJDataTool in the JunkBox_Lib++ (https://github.com/JunkBox-Library)"
#define  OBJDATATOOL_STR_AUTHOR     "JBXL OBJ Data Tool Library (C) 2026 by Fumi.Iseki"
#define  OBJDATATOOL_STR_VER        "version 1.3.0, 1 Jan. 2027"

#define  OBJDATATOOL_MAX_FACET      500     ///< Max Facets number per File

class  OBJData;
class  OBJFacetGeoNode;
class  OBJFacetMtlNode;


//////////////////////////////////////////////////////////////////////////////////////////
//

/**
先頭のデータは SHELLデータへのアンカー．

num_obj はアンカーのみ有効な値を持つ．アンカーでない場合は num_obj == -1

*/
class  OBJData
{
public:
    OBJData(int n=0) { this->init(n);}  ///< n: OBJデータ（SHELLデータ）の総数．デフォルト（n=0）ではアンカーを作る
    virtual ~OBJData(void) { this->free();}

public:
    Buffer  obj_name;
    int     num_obj;                    ///< nextに続くOBJ（SHELL）データの総数．        

    bool    phantom_out;
    bool    no_offset;
    int     engine;

    bool    forUnity;
    bool    forUE;

    AffineTrans<double>* affineTrans;

    OBJData* next;
    OBJFacetGeoNode* geo_node;
    OBJFacetMtlNode* mtl_node;

public:
    void    init(int n);   ///< 初期値を設定する．持っている領域は解放しない
    void    free(void);   ///< 持っているデータを全て解放する
    void    delete_next(void);   ///< 後に続く全てのデータを解放する

    void    setUnity(bool b) { this->forUnity = b;}   ///< Unity 用の出力にするかのフラグだけを変える．通常は setEngine() を使う
    void    setUE(bool b)    { this->forUE    = b;}   ///< Unreal Engine 用の出力にするかのフラグだけを変える．通常は setEngine() を使う
    void    setEngine(int);   ///< 出力先の 3Dエンジンを設定する．JBXL_3D_ENGINE_UNITY，JBXL_3D_ENGINE_UE など

    /// a の独立した複製を保持する．a が現在の affineTrans 自身（または行列を共有するもの）でもよい．
    void    setAffineTrans (AffineTrans<double> a) { replaceAffineTrans(affineTrans, a);}
    void    delAffineTrans (void) { freeAffineTrans(this->affineTrans);}   ///< アフィン変換を解放する

    Vector<double> execAffineTrans(void);

public:
    void    addShell(MeshObjectData* shelldata, bool collider);   ///< メッシュ shelldata を出力用のデータに加える．shelldata の所有権は移らない
    void    closeSolid(void) {}   ///< 何もしない．他の形式と呼び出し方を揃えるための関数

    //void    outputFile(const char* fn, const char* out_path, const char* ptm_dirn, const char* tex_dirn, const char* mtl_dirn);
    //void    output_mtl(char* fn, char* out_dirn, char* ptm_dirn, char* tex_dirn, char* bin_dirn);
    //void    output_obj(char* fn, char* out_dirn, char* ptm_dirn, char* tex_dirn, char* bin_dirn);
    bool    outputFile(const char* fn, const char* out_path, const char* tex_dirn, const char* mtl_dirn);   ///< 失敗した場合は false
    bool    output_mtl(char* fn, char* out_dirn, char* tex_dirn, char* bin_dirn);
    bool    output_obj(char* fn, char* out_dirn, char* tex_dirn, char* bin_dirn);
    //void    output_mtl(const char* mtl_path, const char* tex_dirn);
    //void    output_obj(const char* obj_path, const char* mtl_path);

private:
    /// ファイルを作成して書き込み，閉じる (確定はしない)．作成したファイルは files に加える
    bool    prepare_mtl(std::list<SafeOutputFile>& files, char* fn, char* out_dirn, char* tex_dirn, char* mtl_dirn);
    bool    prepare_obj(std::list<SafeOutputFile>& files, char* fn, char* out_dirn, char* tex_dirn, char* mtl_dirn);
};


inline void  freeOBJData(OBJData* obj) { if(obj!=NULL) { obj->free(); delete obj; obj=NULL;} }



//////////////////////////////////////////////////////////////////////////////////////////
//
class  OBJFacetGeoNode
{
public:
    OBJFacetGeoNode() { this->init();}
    virtual ~OBJFacetGeoNode(void) { this->free();}

public:
    Buffer  material;
    int     num_index;
    int     num_vertex;
    bool    collider;

    int*    data_index;
    Vector<double>* vv;
    Vector<double>* vn;
    UVMap<double>*  vt;

    AffineTrans<double>* uvmap_trans;

    OBJFacetGeoNode* next;

public:
    void    init(void);
    void    free(void); 
    void    delete_next(void);
};


//////////////////////////////////////////////////////////////////////////////////////////
//
class  OBJFacetMtlNode
{
public:
    OBJFacetMtlNode() { this->init();}
    virtual ~OBJFacetMtlNode(void) { this->free();}

public:
    Buffer  material;
    bool    same_material;
    MaterialParam material_param;

    Buffer  map_kd;
    Buffer  map_ks;
    Buffer  map_bump;

    Vector<double> kd;
    Vector<double> ka;
    Vector<double> ks;
    //Vector<double> ke;
    //Vector<double> ns;

    double  dd;
    double  ni;
    int     illum;

    OBJFacetMtlNode* next;

public:
    void    init(void);
    void    free(void); 
    void    delete_next(void);
    void    setup_params(void);
};


}

#endif
