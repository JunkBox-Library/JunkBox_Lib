/**
@brief    メッシュデータから COLLADA (.dae) の XML を組み立て，ファイルに出力するクラス ColladaXML の実装
@file     ColladaTool.cpp
@author   Fumi.Iseki (C)

形状，マテリアル，テクスチャ，シーンの配置，スキンとジョイントを出力する．読み込みの機能は無い．
*/

#include  "ColladaTool.h"


using namespace jbxl;


///////////////////////////////////////////////////////////////////////////////////////////////////
// ColladaXML
// 

ColladaXML::~ColladaXML(void)
{ 
    DEBUG_MODE PRINT_MESG("ColladaXML::DESTRUCTOR:\n");
}


/**
メンバ変数を初期化し，COLLADA の基本の要素を作る．既に持っている XML は解放しない．

@param  meter  長さの単位（1単位当たりのメートル）
@param  axis   上方向の軸．COLLADA_X_UP，COLLADA_Y_UP，COLLADA_Z_UP
@param  ver    COLLADA の版．NULL の場合は COLLADA_STR_VER
*/
void  ColladaXML::init(double meter, int axis, const char* ver)
{
    this->xml_error = false;
    this->initCollada(meter, axis, ver);
    //
    this->joints_template_tag = NULL;
    this->added_joints_xml    = false;
    this->has_joints          = false;
    this->no_offset           = false;

    this->blank_texture = init_Buffer();
    this->phantom_out   = true;
    this->forUnity5     = false;
    this->forUnity      = true;
     
    this->affineTrans   = NULL;;
    // AffineTrans::init() は既存の行列を解放しないので，reset() でコンストラクタ（または clear() 前の処理）が確保した行列を
    // 解放してから単位変換にする．affineSkeleton は ColladaXML が所有し，他と共有しない．
    this->affineSkeleton.reset();
}


void  ColladaXML::free(void)
{
    free_Buffer(&this->blank_texture);
    del_all_xml(&this->xml_tag);
    // 出力用のデータに組み込まれなかった（ジョイント処理をしなかった）ジョイントのテンプレート
    if (!this->added_joints_xml && this->joints_template_tag!=NULL) del_all_xml(&this->joints_template_tag);
    this->joints_template_tag = NULL;

    this->affineSkeleton.free();
    // affineTrans は addScene() で new したもの（ColladaXML が所有）なので，行列とオブジェクト自体を解放する．
    freeAffineTrans(this->affineTrans);
}


/**
持っているデータを解放して，初期状態に戻す．

@param  meter  長さの単位（1単位当たりのメートル）
@param  axis   上方向の軸．COLLADA_X_UP，COLLADA_Y_UP，COLLADA_Z_UP
@param  ver    COLLADA の版．NULL の場合は COLLADA_STR_VER
*/
void  ColladaXML::clear(double meter, int axis, const char* ver)
{
    del_all_xml(&this->xml_tag);
    if (!this->added_joints_xml && this->joints_template_tag!=NULL) del_all_xml(&this->joints_template_tag);
    // init() は以下を初期値で上書きするので，先に解放する（affineSkeleton の行列は init() の中で解放する）．
    free_Buffer(&this->blank_texture);
    freeAffineTrans(this->affineTrans);
    this->init(meter, axis, ver);
}


bool  ColladaXML::isBlankTexture(const char* name)
{
    if (this->blank_texture.buf==NULL) return false;
    if (strncasecmp(_tochar(this->blank_texture.buf), name, strlen(_tochar(this->blank_texture.buf)))) return false;

    return true;
}



////////////////////////////////////////////////////////////////////////////////////////
//

void  ColladaXML::initCollada(double meter, int axis, const char* ver)
{
    Buffer buf;
    if (ver!=NULL) buf = make_Buffer_str(ver);
    else           buf = make_Buffer_str(COLLADA_STR_VER);
    checkBuf(buf);

    // COLLADA
    this->xml_tag     = init_xml_doc();
    this->collada_tag = checkXml(add_xml_node(xml_tag, "COLLADA"));
    //
    checkXml(add_xml_attr_str(this->collada_tag, "xmlns",   COLLADA_STR_XMLNS));
    checkXml(add_xml_attr_str(this->collada_tag, "version", _tochar(buf.buf)));

    // asset
    this->asset_tag          = checkXml(add_xml_node(collada_tag, "asset"));
    this->contributor_tag    = checkXml(add_xml_node(asset_tag, "contributor"));
    this->author_tag         = checkXml(add_xml_node(contributor_tag, "author"));
    this->authoring_tool_tag = checkXml(add_xml_node(contributor_tag, "authoring_tool"));
    this->created_tag        = checkXml(add_xml_node(asset_tag, "created"));
    this->modified_tag       = checkXml(add_xml_node(asset_tag, "modified"));
    this->unit_tag           = checkXml(add_xml_node(asset_tag, "unit"));
    this->up_axis_tag        = checkXml(add_xml_node(asset_tag, "up_axis"));
    
    //char* ltime = get_localtime('-', 'T', ':', 'Z');
    char* ltime = get_local_timestamp(time(0), "%Y-%m-%dT%H:%M:%SZ");
    //
    checkXml(add_xml_content_node(this->author_tag, COLLADA_STR_AUTHOR));
    checkXml(add_xml_content_node(this->authoring_tool_tag, COLLADA_STR_TOOL));
    checkXml(add_xml_content_node(this->created_tag,  ltime));
    checkXml(add_xml_content_node(this->modified_tag, ltime));
    checkXml(add_xml_attr_str(this->unit_tag, "name", "meter"));
    checkXml(add_xml_attr_float(this->unit_tag, "meter", (float)meter));
    ::free(ltime);

    if      (axis==COLLADA_X_UP) checkXml(add_xml_content_node(this->up_axis_tag, "X_UP"));
    else if (axis==COLLADA_Y_UP) checkXml(add_xml_content_node(this->up_axis_tag, "Y_UP"));
    else                         checkXml(add_xml_content_node(this->up_axis_tag, "Z_UP"));

    this->library_images_tag      = checkXml(add_xml_node(this->collada_tag, "library_images"));
    this->library_effects_tag     = checkXml(add_xml_node(this->collada_tag, "library_effects"));
    this->library_materials_tag   = checkXml(add_xml_node(this->collada_tag, "library_materials"));
    this->library_geometries_tag  = checkXml(add_xml_node(this->collada_tag, "library_geometries"));
    this->library_controllers_tag = checkXml(add_xml_node(this->collada_tag, "library_controllers"));

    // library_physics_models
    this->library_physics_models_tag = checkXml(add_xml_node(this->collada_tag, "library_physics_models"));
    this->physics_model_tag          = checkXml(add_xml_node(this->library_physics_models_tag, "physics_model"));
    checkXml(add_xml_attr_str(this->physics_model_tag, "id",   "Physics_Model"));
    checkXml(add_xml_attr_str(this->physics_model_tag, "name", "Physics_Model"));

    // library_physics_scenes
    this->library_physics_scenes_tag = checkXml(add_xml_node(this->collada_tag, "library_physics_scenes"));
    this->physics_scene_tag          = checkXml(add_xml_node(this->library_physics_scenes_tag, "physics_scene"));
    checkXml(add_xml_attr_str(physics_scene_tag, "id",   "Physics_Scene"));
    checkXml(add_xml_attr_str(physics_scene_tag, "name", "Physics_Scene"));
    this->instance_physics_model_tag = checkXml(add_xml_node(this->physics_scene_tag, "instance_physics_model"));
    checkXml(add_xml_attr_str(this->instance_physics_model_tag, "url", "#Physics_Model"));
    //tXML* technique_tag = add_xml_node(this->physics_scene_tag, "technique_common");
    //tXML* gravity_tag = add_xml_node(this->technique_tag, "gravity");
    //add_xml_content(this->gravity_tag, "0.000000 -9.810000 0.000000");

    // library_visual_scenes
    this->library_visual_scenes_tag = checkXml(add_xml_node(this->collada_tag, "library_visual_scenes"));
    this->visual_scene_tag          = checkXml(add_xml_node(this->library_visual_scenes_tag, "visual_scene"));
    checkXml(add_xml_attr_str(this->visual_scene_tag, "id",   "Scene"));
    checkXml(add_xml_attr_str(this->visual_scene_tag, "name", "Scene"));

    // scence
    this->scene_tag = checkXml(add_xml_node(this->collada_tag, "scene"));
    this->instance_physics_scene_tag = checkXml(add_xml_node(this->scene_tag, "instance_physics_scene"));
    checkXml(add_xml_attr_str(this->instance_physics_scene_tag, "url", "#Physics_Scene"));
    this->instance_visual_scene_tag = checkXml(add_xml_node(this->scene_tag, "instance_visual_scene"));
    checkXml(add_xml_attr_str(this->instance_visual_scene_tag, "url", "#Scene"));
    //

    free_Buffer(&buf);
}


/**
void  ColladaXML::addShell(MeshObjectData* shelldata, bool collider, SkinJointData* skin_joint, tXML* joints_template)

Collada XMLに一個の SHELLを追加．
joints_template の所有権は addShell() に移る．使用しない joints_template は addShell() 内で解放する．

@param  shelldata        SHELL のデータ
@param  collider         コライダーを付けるか
@param  skin_joint       スキンのジョイントのデータ．無い場合は NULL．mPelvis が無い場合は，静的なメッシュとして出力する
@param  joints_template  ジョイントのテンプレートの XML．無い場合は NULL
*/
void  ColladaXML::addShell(MeshObjectData* shelldata, bool collider, SkinJointData* skin_joint, tXML* joints_template)
{
    if (shelldata==NULL) {
        if (joints_template!=NULL) del_all_xml(&joints_template);
        return;
    }

    // mPelvis の無いスキンは，Avatar の配置行列を作れない（addScene()）ため，ジョイント処理をせずに静的なメッシュとして出力する．
    // 暫定的な処置．mPelvis 以外のジョイントを基準にした配置は今後の検討事項．
    if (skin_joint!=NULL && !hasPelvisJoint(skin_joint)) {
        const char* name = (const char*)shelldata->alt_name.buf;
        if (name==NULL) name = (const char*)shelldata->data_name.buf;
        PRINT_MESG("WARNING: ColladaXML::addShell: mPelvis is not found in the joints of %s. Joint processing for DAE was not performed (output as static mesh).\n", name!=NULL ? name : "(no name)");
        skin_joint = NULL;
        if (joints_template!=NULL) {
            if (this->joints_template_tag==NULL) this->joints_template_tag = joints_template;   // 後の Shellで使う
            else del_all_xml(&joints_template);
            joints_template = NULL;
        }
    }

    this->has_joints = false;
    if (skin_joint!=NULL) {
        if (joints_template!=NULL || this->joints_template_tag!=NULL) this->has_joints = true;
        if (joints_template!=NULL) {
            if (this->joints_template_tag==NULL) {
                this->joints_template_tag = joints_template;
            }
            else {
                del_all_xml(&joints_template);
            }
        }
    }
    else if (joints_template!=NULL) {
        // スキンの無い SHELL に渡された joints_template は使わない．呼び出し側（OARTool）は addShell() に渡した後で
        // 解放しない（所有権は addShell() に移る）ので，ここで解放する．
        del_all_xml(&joints_template);
    }

    // スキンを持つ（controller を作る）SHELL では，重みの無い頂点に最も近い頂点の重みをコピーする（GLTFData::addShell() と同じ処理）．
    // 補完しないと重み 0 のまま出力され，Unity では参照しているジョイント (joint 0) の重みが 1 にされる．
    // shelldata の weight_value は書き換えられる（呼び出し側の OARTool は addShell() の後で shelldata を解放する）．
    if (skin_joint!=NULL) {
        const char* name = (const char*)shelldata->alt_name.buf;
        if (name==NULL) name = (const char*)shelldata->data_name.buf;
        if (name==NULL) name = "(no name)";
        //
        int ret = FillEmptyWeights(shelldata->facet);
        if (ret<0) {
            // 補完が途中で失敗した（重みは一部だけ書き換えられている）．不完全なスキンデータを出力しないよう，DAE をエラーにする．
            PRINT_MESG("ERROR: ColladaXML::addShell: failed to fill the empty weights of %s. the DAE is not output.\n", name);
            this->xml_error  = true;
            this->has_joints = false;
            return;
        }
        else if (ret>0) {
            // 重みを持つ頂点が無い SHELL は，スキンを付けずに（静的なメッシュとして）出力する．skin_joint は借用なので解放しない．
            // joints_template は上で joints_template_tag に保持されているので，後の SHELL で使われる（mPelvis が無い場合と同じ）．
            PRINT_MESG("WARNING: ColladaXML::addShell: no vertex in %s has weights. output as static mesh.\n", name);
            skin_joint = NULL;
            this->has_joints = false;
        }
    }
    //
    char* geom_id = this->addGeometry(shelldata);                           // 幾何情報を配置
    char* ctrl_id = this->addController(geom_id, shelldata, skin_joint);    // Joints 情報を配置
    this->addScene(geom_id, ctrl_id, shelldata, collider, skin_joint);      // Scene への配置（位置，サイズ，回転，コライダー, Joints）
    
    if (geom_id!=NULL) ::free(geom_id);
    if (ctrl_id!=NULL) ::free(ctrl_id);
    return;
}


void  ColladaXML::closeSolid(void)
{
    if (this->added_joints_xml) {
        tXML* pelvis_tag = get_xml_attr_node(joints_template_tag, "name","\"mPelvis\"");
        if (pelvis_tag!=NULL) {
            this->deleteNousedJoints(pelvis_tag);   // matrixデータの無い jointデータを削除
        }
        else {
            PRINT_MESG("WARNING: ColladaXML::closeObject: not found mPelvis in Joints template file.\n");
        }
    }
    return;
}


/**
geometry に対するスキンの controller 要素を追加する．

@param  geometry_id  addGeometry() で得た ID
@param  shelldata    SHELL のデータ
@param  skin_joint  スキンのジョイントのデータ
@return 作成した controller 要素の ID（先頭に # が付く）．要 %free()（C の関数）．失敗した場合は NULL
*/
char*  ColladaXML::addController(const char* geometry_id, MeshObjectData* shelldata, SkinJointData* skin_joint)
{
    if (geometry_id==NULL || shelldata==NULL || skin_joint==NULL) return NULL;

    Buffer geometry_name = dup_Buffer(shelldata->alt_name);
    if (shelldata->alt_name.buf!=NULL) checkBuf(geometry_name);     // 確保の失敗 (別の名前で出力しない)
    if (geometry_name.buf==NULL) geometry_name = make_Buffer_str(geometry_id+1);
    checkBuf(geometry_name);
    Buffer randomstr = make_Buffer_randomstr(8);
    checkBuf(randomstr);

    Buffer controller_id = make_Buffer_str("#AVATAR_");

    checkBuf(controller_id);
    checkCat(cat_Buffer(&randomstr, &controller_id));

    tXML* controller_tag = checkXml(add_xml_node(library_controllers_tag, "controller"));
    checkXml(add_xml_attr_str(controller_tag, "id", _tochar(controller_id.buf + 1)));
    checkXml(add_xml_attr_str(controller_tag, "name",  "avater"));

    tXML* skin_tag = checkXml(add_xml_node(controller_tag, "skin"));
    checkXml(add_xml_attr_str(skin_tag, "source", _tochar(geometry_id)));

    // 行列を確保できなかった (要素が失われている) スキンの行列は出力しない (xml_error)
    bool skin_mtx_err = skin_joint->bind_shape.is_error();
    for (int jnt=0; jnt<skin_joint->joint_names.get_size(); jnt++) {
        if (skin_joint->inverse_bind!=NULL && jnt<skin_joint->num_joints && skin_joint->inverse_bind[jnt].is_error()) skin_mtx_err = true;
    }
    if (skin_mtx_err) {
        PRINT_MESG("ColladaXML::addController: ERROR: skin matrix is invalid (no more memory).\n");
        xml_error = true;
    }

    // bind_shape_matrix
    tXML* bind_shape_tag = checkXml(add_xml_node(skin_tag, "bind_shape_matrix"));
    for (int i=1; i<=4; i++) {
        for (int j=1; j<=4; j++) {
            checkXml(append_xml_content_node(bind_shape_tag, numToStr(skin_joint->bind_shape.element(i, j))));
        }
    }

    // source JOINT
    Buffer joint_id = make_Buffer_str("#SOURCE_JOINT_");
    checkBuf(joint_id);
    checkCat(cat_Buffer(&randomstr, &joint_id));
    Buffer joint_name_id = make_Buffer_str("#SOURCE_JOINT_ARRAY_");
    checkBuf(joint_name_id);
    checkCat(cat_Buffer(&randomstr, &joint_name_id));

    tXML* joint_tag = checkXml(add_xml_node(skin_tag, "source"));
    checkXml(add_xml_attr_str(joint_tag, "id", _tochar(joint_id.buf + 1)));

    int num_joints = skin_joint->joint_names.get_size();
    tXML* joint_name_tag = checkXml(add_xml_node(joint_tag, "Name_array"));
    checkXml(add_xml_attr_str(joint_name_tag, "id", _tochar(joint_name_id.buf + 1)));
    checkXml(add_xml_attr_int(joint_name_tag, "count", num_joints));

    for (int jnt=0; jnt<num_joints; jnt++) {
        const char* joint_name = (const char*)skin_joint->joint_names.get_value(jnt);
        if (joint_name!=NULL) checkXml(append_xml_content_node(joint_name_tag, joint_name));    // 名前の無いジョイントは従来どおり飛ばす
    }
    addSimpleTechniqueAccessor(joint_tag, _tochar(joint_name_id.buf), num_joints, 1, "JOINT", "name");

    // source INVERSE_BIND_MATRIX
    Buffer invbind_id = make_Buffer_str("#SOURCE_INVBIND_");
    checkBuf(invbind_id);
    checkCat(cat_Buffer(&randomstr, &invbind_id));
    Buffer invbind_float_id = make_Buffer_str("#SOURCE_INVBIND_ARRAY_");
    checkBuf(invbind_float_id);
    checkCat(cat_Buffer(&randomstr, &invbind_float_id));

    tXML* invbind_tag = checkXml(add_xml_node(skin_tag, "source"));
    checkXml(add_xml_attr_str(invbind_tag, "id", _tochar(invbind_id.buf + 1)));

    tXML* invbind_float_tag = checkXml(add_xml_node(invbind_tag, "float_array"));
    checkXml(add_xml_attr_str(invbind_float_tag, "id", _tochar(invbind_float_id.buf + 1)));
    checkXml(add_xml_attr_int(invbind_float_tag, "count", num_joints*16));

    for (int jnt=0; jnt<num_joints; jnt++) {
        for (int i=1; i<=4; i++) {
            for (int j=1; j<=4; j++) {
                checkXml(append_xml_content_node(invbind_float_tag, numToStr(skin_joint->inverse_bind[jnt].element(i, j))));
            }
        }
    }
    addSimpleTechniqueAccessor(invbind_tag, _tochar(invbind_float_id.buf), num_joints, 16, "TRANSFORM", "float4x4");

    // source WEIGHT
    Vector<int>* weight_index = NULL;       // 各要素は (0, 0, 0) = データなし
    if (shelldata->ttl_vertex>0 && num_joints>0 && shelldata->ttl_vertex<=INT_MAX/num_joints) {
        weight_index = newArray<Vector<int> >(shelldata->ttl_vertex*num_joints);
    }
    if (weight_index==NULL) {
        free_Buffer(&geometry_name);
        free_Buffer(&randomstr);
        free_Buffer(&controller_id);
        free_Buffer(&joint_id);
        free_Buffer(&joint_name_id);
        free_Buffer(&invbind_id);
        free_Buffer(&invbind_float_id);
        return NULL;
    }
    char* weight_id = addWeightSource(skin_tag, shelldata, weight_index, num_joints);

    // joints
    tXML* joints_tag = checkXml(add_xml_node(skin_tag, "joints"));
    tXML* input_joint_tag = checkXml(add_xml_node(joints_tag, "input"));
    checkXml(add_xml_attr_str(input_joint_tag, "semantic", "JOINT"));
    checkXml(add_xml_attr_str(input_joint_tag, "source", _tochar(joint_id.buf)));

    tXML* input_invbind_tag = checkXml(add_xml_node(joints_tag, "input"));
    checkXml(add_xml_attr_str(input_invbind_tag, "semantic", "INV_BIND_MATRIX"));
    checkXml(add_xml_attr_str(input_invbind_tag, "source", _tochar(invbind_id.buf)));

    // vertex_weights
    tXML* vertex_weights_tag = checkXml(add_xml_node(skin_tag, "vertex_weights"));
    tXML* input_joint2_tag = checkXml(add_xml_node(vertex_weights_tag, "input"));
    checkXml(add_xml_attr_str(input_joint2_tag, "semantic", "JOINT"));
    checkXml(add_xml_attr_str(input_joint2_tag, "source", _tochar(joint_id.buf)));
    checkXml(add_xml_attr_int(input_joint2_tag, "offset", 0));

    tXML* input_weight_tag = checkXml(add_xml_node(vertex_weights_tag, "input"));
    checkXml(add_xml_attr_str(input_weight_tag, "semantic", "WEIGHT"));
    checkXml(add_xml_attr_str(input_weight_tag, "source", weight_id));
    checkXml(add_xml_attr_int(input_weight_tag, "offset", 1));

    tXML* vcount_tag = checkXml(add_xml_node(vertex_weights_tag, "vcount"));
    tXML* vindex_tag = checkXml(add_xml_node(vertex_weights_tag, "v"));

    int snum = 0;
    int wnum = 0;
    int vnum = 0;
    int prev_vertex = -1;
    //
    for (int i=0; i<shelldata->ttl_vertex*num_joints; i++) {
        if (weight_index[i].z==TRUE) {
            if (prev_vertex==-1) prev_vertex = weight_index[i].x;               // vertex number
            checkXml(append_xml_content_node(vindex_tag, itostr(weight_index[i].y)));     // joint number
            checkXml(append_xml_content_node(vindex_tag, itostr(wnum)));
            //            
            if (prev_vertex!=weight_index[i].x) {
                checkXml(append_xml_content_node(vcount_tag, itostr(vnum)));
                prev_vertex = weight_index[i].x;
                snum++;
                vnum = 1;
            }
            else vnum++;
            wnum++;
        }
    }
    checkXml(append_xml_content_node(vcount_tag, itostr(vnum)));
    snum++;
    
    if (snum!=shelldata->ttl_vertex) {
        PRINT_MESG("WARNING: ColladaXML::addController: Vcount and Vertex number missmatched (%d != %d), Valid data num = %d\n", snum, shelldata->ttl_vertex, wnum);
    }
    checkXml(add_xml_attr_str(vertex_weights_tag, "count", itostr(snum)));

    free_Buffer(&geometry_name);
    free_Buffer(&randomstr);
    free_Buffer(&joint_id);
    free_Buffer(&joint_name_id);
    free_Buffer(&invbind_id);
    free_Buffer(&invbind_float_id);
    if (weight_id!=NULL) ::free(weight_id);
    delete[] weight_index;

    return _tochar(controller_id.buf);
}


/**
SHELL の形状を geometry 要素として追加する．

@param  shelldata  SHELL のデータ
@return 作成した geometry 要素の ID（先頭に # が付く）．要 %free()（C の関数）．失敗した場合は NULL
*/
char*  ColladaXML::addGeometry(MeshObjectData* shelldata)
{
    if (shelldata==NULL) return NULL;

    // ID String
    Buffer randomstr = make_Buffer_randomstr(8);
    checkBuf(randomstr);
    Buffer geometry_id = make_Buffer_str("#GEOMETRY_");
    checkBuf(geometry_id);
    checkCat(cat_Buffer(&randomstr, &geometry_id));

    //Buffer geometry_name = dup_Buffer(shelldata->data_name);
    Buffer geometry_name = dup_Buffer(shelldata->alt_name);
    if (shelldata->alt_name.buf!=NULL) checkBuf(geometry_name);     // 確保の失敗 (別の名前で出力しない)
    if (geometry_name.buf!=NULL) {
        checkCat(cat_s2Buffer("_", &geometry_name));
        checkCat(cat_Buffer(&randomstr, &geometry_name));
    }
    else {
        geometry_name = make_Buffer_str(geometry_id.buf + 1);
        checkBuf(geometry_name);
    }
    checkCat(copy_Buffer(&geometry_name, &shelldata->alt_name));

    // library_geometries
    tXML* geomrtry_tag = checkXml(add_xml_node(library_geometries_tag, "geometry"));
    checkXml(add_xml_attr_str(geomrtry_tag, "id",   _tochar(geometry_id.buf + 1)));
    checkXml(add_xml_attr_str(geomrtry_tag, "name", _tochar(geometry_name.buf)));
    tXML* mesh_tag = checkXml(add_xml_node(geomrtry_tag, "mesh"));

    // Source & Vertices
    char* psitin_id = addVertexSource(mesh_tag, shelldata);
    char* normal_id = addNormalSource(mesh_tag, shelldata);
    char* texcrd_id = addTexcrdSource(mesh_tag, shelldata);
    char* vertex_id = addVerticesPos (mesh_tag, psitin_id);

    // Polylist
    addPolylists(mesh_tag, shelldata, vertex_id, normal_id, texcrd_id);

    freeNull(psitin_id);
    freeNull(normal_id);
    freeNull(vertex_id);
    freeNull(texcrd_id);

    free_Buffer(&randomstr);
    free_Buffer(&geometry_name);

    return _tochar(geometry_id.buf);
}


/**
頂点の座標の source 要素を追加する．

@param  tag        source 要素を追加するノード
@param  shelldata  SHELL のデータ
@return 作成した source 要素の ID（先頭に # が付く）．要 %free()（C の関数）．引数が NULL の場合は NULL
*/
char*  ColladaXML::addVertexSource(tXML* tag, MeshObjectData* shelldata)
{
    if (tag==NULL || shelldata==NULL) return NULL;

    Buffer randomstr = make_Buffer_randomstr(8);

    checkBuf(randomstr);
    Buffer source_id = make_Buffer_str("#SOURCE_POS_");
    checkBuf(source_id);
    Buffer source_array_id = make_Buffer_str("#SOURCE_POS_ARRAY_");
    checkBuf(source_array_id);
    checkCat(cat_Buffer(&randomstr, &source_id));
    checkCat(cat_Buffer(&randomstr, &source_array_id));

    int vnum = shelldata->ttl_vertex;
    tXML* source_tag = checkXml(add_xml_node(tag, "source"));
    checkXml(add_xml_attr_str(source_tag, "id", _tochar(source_id.buf + 1)));
    tXML* source_array_tag = checkXml(add_xml_node(source_tag, "float_array"));
    checkXml(add_xml_attr_str(source_array_tag, "id", _tochar(source_array_id.buf + 1)));
    checkXml(add_xml_attr_int(source_array_tag, "count", vnum*3));                            // 3 -> X, Y, Z の次元数
    //
    if (contentArea(source_array_tag, shelldata->ttl_vertex*10)) {
        MeshFacetNode* facet = shelldata->facet;
        while (facet!=NULL) {
            Vector<double>* vect = facet->vertex_value;
            for (int i=0; i<facet->num_vertex; i++) {
                checkXml(append_xml_content_node(source_array_tag, numToStr(vect[i].x)));
                checkXml(append_xml_content_node(source_array_tag, numToStr(vect[i].y)));
                checkXml(append_xml_content_node(source_array_tag, numToStr(vect[i].z)));
            }
            facet = facet->next;
        }   
    }
    addPosTechniqueAccessor(source_tag, _tochar(source_array_id.buf), vnum);
    
    free_Buffer(&randomstr);
    free_Buffer(&source_array_id);

    return _tochar(source_id.buf);
}


/**
法線の source 要素を追加する．

@param  tag        source 要素を追加するノード
@param  shelldata  SHELL のデータ
@return 作成した source 要素の ID（先頭に # が付く）．要 %free()（C の関数）．引数が NULL の場合は NULL
*/
char*  ColladaXML::addNormalSource(tXML* tag, MeshObjectData* shelldata)
{
    if (tag==NULL || shelldata==NULL) return NULL;

    Buffer randomstr = make_Buffer_randomstr(8);

    checkBuf(randomstr);
    Buffer source_id = make_Buffer_str("#SOURCE_NORMAL_");
    checkBuf(source_id);
    Buffer source_array_id = make_Buffer_str("#SOURCE_NORMAL_ARRAY_");
    checkBuf(source_array_id);
    checkCat(cat_Buffer(&randomstr, &source_id));
    checkCat(cat_Buffer(&randomstr, &source_array_id));

    int vnum = shelldata->ttl_vertex;
    tXML* source_tag = checkXml(add_xml_node(tag, "source"));
    checkXml(add_xml_attr_str(source_tag, "id", _tochar(source_id.buf + 1)));
    tXML* source_array_tag = checkXml(add_xml_node(source_tag, "float_array"));
    checkXml(add_xml_attr_str(source_array_tag, "id", _tochar(source_array_id.buf + 1)));
    checkXml(add_xml_attr_int(source_array_tag, "count", vnum*3));                            // 3 -> X, Y, Z の次元数
    //
    if (contentArea(source_array_tag, shelldata->ttl_vertex*10)) {
        MeshFacetNode* facet = shelldata->facet;
        while (facet!=NULL) {
            // 零ベクトルの法線を補う (OBJ, FBX と同じ規則)．PLANAR の UV は元の法線で計算するので，複製を補う
            Vector<double>* vect = NULL;
            if (facet->normal_value!=NULL && facet->num_vertex>0) vect = newArray<Vector<double> >(facet->num_vertex);
            if (vect!=NULL) {
                for (int i=0; i<facet->num_vertex; i++) vect[i] = facet->normal_value[i];
                if (FillZeroNormals(facet->vertex_value, vect, facet->num_vertex, facet->data_index, facet->num_index)<0) {
                    deleteArrayNull(vect);
                }
            }
            if (vect==NULL && facet->normal_value!=NULL && facet->num_vertex>0) {
                PRINT_MESG("ColladaXML::addNormalSource: ERROR: failed to fill zero normals.\n");
                xml_error = true;
                break;
            }
            for (int i=0; i<facet->num_vertex && vect!=NULL; i++) {
                checkXml(append_xml_content_node(source_array_tag, numToStr(vect[i].x)));
                checkXml(append_xml_content_node(source_array_tag, numToStr(vect[i].y)));
                checkXml(append_xml_content_node(source_array_tag, numToStr(vect[i].z)));
            }
            deleteArrayNull(vect);
            facet = facet->next;
        }
    }
    addPosTechniqueAccessor(source_tag, _tochar(source_array_id.buf), vnum);
    
    free_Buffer(&randomstr);
    free_Buffer(&source_array_id);

    return _tochar(source_id.buf);
}


// UVマップの出力
char*  ColladaXML::addTexcrdSource(tXML* tag, MeshObjectData* shelldata)
{
    if (tag==NULL || shelldata==NULL) return NULL;

    Buffer randomstr = make_Buffer_randomstr(8);

    checkBuf(randomstr);
    Buffer source_id = make_Buffer_str("#SOURCE_MAP_");
    checkBuf(source_id);
    Buffer source_array_id = make_Buffer_str("#SOURCE_MAP_ARRAY_");
    checkBuf(source_array_id);
    checkCat(cat_Buffer(&randomstr, &source_id));
    checkCat(cat_Buffer(&randomstr, &source_array_id));

    int vnum = shelldata->ttl_vertex;
    tXML* source_tag = checkXml(add_xml_node(tag, "source"));
    checkXml(add_xml_attr_str(source_tag, "id", _tochar(source_id.buf + 1)));
    tXML* source_array_tag = checkXml(add_xml_node(source_tag, "float_array"));
    checkXml(add_xml_attr_str(source_array_tag, "id", _tochar(source_array_id.buf + 1)));
    checkXml(add_xml_attr_int(source_array_tag, "count", vnum*2));                            // 2 -> S,T (U, V) の次元数
    //
    if (contentArea(source_array_tag, shelldata->ttl_texcrd*10)) {
        MeshFacetNode* facet = shelldata->facet;
        while (facet!=NULL) {
            UVMap<double>* uvmap = newArray<UVMap<double> >(facet->num_texcrd);
            if (uvmap!=NULL && facet->texcrd_value!=NULL) {
                for (int i=0; i<facet->num_texcrd; i++) uvmap[i] = facet->texcrd_value[i];
                // PLANAR Texture
                if (facet->material_param.mapping==MATERIAL_MAPPING_PLANAR) {
                    Vector<double> scale(1.0, 1.0, 1.0);
                    if (shelldata->affineTrans!=NULL) scale = shelldata->affineTrans->getScale();
                    facet->generatePlanarUVMap(scale, uvmap);
                }
                facet->execAffineTransUVMap(uvmap, facet->num_texcrd);

                for (int i=0; i<facet->num_texcrd; i++) {
                    checkXml(append_xml_content_node(source_array_tag, numToStr(uvmap[i].u)));
                    checkXml(append_xml_content_node(source_array_tag, numToStr(uvmap[i].v)));
                }
            }
            deleteArrayNull(uvmap);
            facet = facet->next;
        }
    }
    addMapTechniqueAccessor(source_tag, _tochar(source_array_id.buf), vnum);
    
    free_Buffer(&randomstr);
    free_Buffer(&source_array_id);

    return _tochar(source_id.buf);
}


/**
char*  ColladaXML::addWeightSource(tXML* tag, MeshObjectData* shelldata, Vector<int>* weight_index, int num_joints)

@param  tag        source 要素を追加するノード
@param  shelldata  SHELL のデータ
@param[out] weight_index  頂点，ジョイント，データの有無の組の格納先
@param      num_joints    ジョイントの数
@retval  weight_index[].x: vertex No.
@retval  weight_index[].y: joint No.
@retval  weight_index[].z: FALSE->データなし, TRUE->データあり
@return  source_id
*/
char*  ColladaXML::addWeightSource(tXML* tag, MeshObjectData* shelldata, Vector<int>* weight_index, int num_joints)
{
    if (tag==NULL || shelldata==NULL || weight_index==NULL) return NULL;

    Buffer randomstr = make_Buffer_randomstr(8);

    checkBuf(randomstr);
    Buffer source_id = make_Buffer_str("#SOURCE_WEIGHT_");
    checkBuf(source_id);
    Buffer source_array_id = make_Buffer_str("#SOURCE_WEIGHT_ARRAY_");
    checkBuf(source_array_id);
    checkCat(cat_Buffer(&randomstr, &source_id));
    checkCat(cat_Buffer(&randomstr, &source_array_id));

    tXML* source_tag = checkXml(add_xml_node(tag, "source"));
    checkXml(add_xml_attr_str(source_tag, "id", _tochar(source_id.buf + 1)));
    tXML* source_array_tag = checkXml(add_xml_node(source_tag, "float_array"));
    checkXml(add_xml_attr_str(source_array_tag, "id", _tochar(source_array_id.buf + 1)));
    //
    int count = 0;
    int vnum  = 0;
    if (contentArea(source_array_tag, shelldata->ttl_vertex*10)) {          // 1データ 10桁の領域．予め確保した方が早い．
        MeshFacetNode* facet = shelldata->facet;
        while (facet!=NULL) {
            ArrayParam<int>* weight = facet->weight_value;
            for (int i=0; i<facet->num_vertex; i++) {
                int total = 0;
                int jnum = weight[i].get_size();        // その頂点で有効なジョイントの最大値
                for (int j=0; j<jnum; j++) {
                    total += weight[i].get_value(j);
                }

                if (total!=0) {
                    for (int j=0; j<num_joints; j++) {
                        weight_index[num_joints*vnum + j].x = i;
                        weight_index[num_joints*vnum + j].y = j;
                        weight_index[num_joints*vnum + j].z = FALSE;

                        int weight_value = 0;
                        if (j<jnum) weight_value = weight[i].get_value(j);

                        if (weight_value!=0) {
                            double value = weight_value/(double)total;
                            checkXml(append_xml_content_node(source_array_tag, numToStr(value)));
                            weight_index[vnum*num_joints + j].z = TRUE;
                            count++;
                        }
                    }
                }
                else {
                    weight_index[vnum*num_joints].x = i;
                    weight_index[vnum*num_joints].y = 0;
                    weight_index[vnum*num_joints].z = TRUE;
                    checkXml(append_xml_content_node(source_array_tag, "0.000000"));
                    count++;
                }
                vnum++;
            }
            facet = facet->next;
        }
    }
    checkXml(add_xml_attr_int(source_array_tag, "count", count));

    if (vnum!=shelldata->ttl_vertex) {
        PRINT_MESG("WARNING: ColladaXML::addWeightSource: no match vertex num (%d != %d)\n", vnum, shelldata->ttl_vertex);
    }
    addSimpleTechniqueAccessor(source_tag, _tochar(source_array_id.buf), count, 1, "WEIGHT", "float");

    free_Buffer(&randomstr);
    free_Buffer(&source_array_id);
    return _tochar(source_id.buf);
}


char*  ColladaXML::addVerticesPos(tXML* tag, const char* position_id)
{
    if (tag==NULL || position_id==NULL) return NULL;

    Buffer randomstr = make_Buffer_randomstr(8);

    checkBuf(randomstr);
    Buffer vertex_id = make_Buffer_str("#VERTEX_");
    checkBuf(vertex_id);
    checkCat(cat_Buffer(&randomstr, &vertex_id));

    // Vertices
    tXML* vertices_tag = checkXml(add_xml_node(tag, "vertices"));
    checkXml(add_xml_attr_str(vertices_tag, "id", _tochar(vertex_id.buf + 1)));
    tXML* input_position_tag = checkXml(add_xml_node(vertices_tag, "input"));
    checkXml(add_xml_attr_str(input_position_tag, "semantic", "POSITION"));
    checkXml(add_xml_attr_str(input_position_tag, "source", position_id));

    free_Buffer(&randomstr);

    return _tochar(vertex_id.buf);
}


void   ColladaXML::addSimpleTechniqueAccessor(tXML* source_tag, const char* source_array_id, int count, int stride, const char* name, const char* type)
{
    if (source_tag==NULL || source_array_id==NULL) return;

    tXML* technique_common_tag = checkXml(add_xml_node(source_tag, "technique_common"));
    tXML* accessor_tag  = checkXml(add_xml_node(technique_common_tag, "accessor"));
    checkXml(add_xml_attr_str(accessor_tag, "source", source_array_id));
    checkXml(add_xml_attr_int(accessor_tag, "count", count));
    checkXml(add_xml_attr_int(accessor_tag, "stride", stride));
    tXML* param_tag = checkXml(add_xml_node(accessor_tag, "param"));
    checkXml(add_xml_attr_str(param_tag, "name", name));
    checkXml(add_xml_attr_str(param_tag, "type", type));

    return;
}


void   ColladaXML::addPosTechniqueAccessor(tXML* source_tag, const char* source_array_id, int count)
{
    if (source_tag==NULL || source_array_id==NULL) return;

    tXML* technique_common_tag = checkXml(add_xml_node(source_tag, "technique_common"));
    tXML* accessor_tag = checkXml(add_xml_node(technique_common_tag, "accessor"));
    checkXml(add_xml_attr_str(accessor_tag, "source", source_array_id));
    checkXml(add_xml_attr_int(accessor_tag, "count", count));
    checkXml(add_xml_attr_int(accessor_tag, "stride", 3));

    tXML* param_x_tag = checkXml(add_xml_node(accessor_tag, "param"));
    tXML* param_y_tag = checkXml(add_xml_node(accessor_tag, "param"));
    tXML* param_z_tag = checkXml(add_xml_node(accessor_tag, "param"));
    checkXml(add_xml_attr_str(param_x_tag, "name", "X"));
    checkXml(add_xml_attr_str(param_y_tag, "name", "Y"));
    checkXml(add_xml_attr_str(param_z_tag, "name", "Z"));
    checkXml(add_xml_attr_str(param_x_tag, "type", "float"));
    checkXml(add_xml_attr_str(param_y_tag, "type", "float"));
    checkXml(add_xml_attr_str(param_z_tag, "type", "float"));

    return;
}


void   ColladaXML::addMapTechniqueAccessor(tXML* source_tag, const char* source_array_id, int count)
{
    if (source_tag==NULL || source_array_id==NULL) return;

    tXML* technique_common_tag = checkXml(add_xml_node(source_tag, "technique_common"));
    tXML* accessor_tag = checkXml(add_xml_node(technique_common_tag, "accessor"));
    checkXml(add_xml_attr_str(accessor_tag, "source", source_array_id));
    checkXml(add_xml_attr_int(accessor_tag, "count", count));
    checkXml(add_xml_attr_int(accessor_tag, "stride", 2));

    tXML* param_s_tag = checkXml(add_xml_node(accessor_tag, "param"));
    tXML* param_t_tag = checkXml(add_xml_node(accessor_tag, "param"));
    checkXml(add_xml_attr_str(param_s_tag, "name", "S"));
    checkXml(add_xml_attr_str(param_t_tag, "name", "T"));
    checkXml(add_xml_attr_str(param_s_tag, "type", "float"));
    checkXml(add_xml_attr_str(param_t_tag, "type", "float"));

    return;
}


// Polylists
void   ColladaXML::addPolylists(tXML* mesh_tag, MeshObjectData* shelldata, const char* vertex_id, const char* normal_id, const char* texcrd_id)
{
    if (mesh_tag==NULL || vertex_id==NULL || shelldata==NULL) return;

    int pnum = 0;
    MeshFacetNode* facet = shelldata->facet;

    while (facet!=NULL) {
        //
        tXML* polylist_tag = checkXml(add_xml_node(mesh_tag, "polylist"));
        checkXml(add_xml_attr_int(polylist_tag, "count", facet->num_polygon));

        // Material
        if (facet->material_param.enable && facet->material_id.buf!=NULL) {
            //
            checkXml(add_xml_attr_str(polylist_tag, "material", _tochar(facet->material_id.buf + 1)));
            if (!facet->same_material) {
                char* material = _tochar(facet->material_id.buf + 1);
                bool exist_same_material = existSameID(library_materials_tag, "<library_materials><material>", material);
                if (!exist_same_material) { // 一番最初
                    char* material_url = addMaterial(_tochar(facet->material_id.buf + 1));
                    char* file_id = addImage(facet->material_param.getTextureName());
                    tXML* profile_tag = addEffect(material_url, file_id, facet->material_param);
                    ::free(material_url);
                    ::free(file_id);
                    // Bumpmap
                    char* bump_id = addImage(facet->material_param.getBumpMapName());
                    if (bump_id!=NULL) {
                        addExtraBumpmap(profile_tag, bump_id);
                        ::free(bump_id);
                    }
                }
            }
        }

        //
        tXML* input_vertex_tag = checkXml(add_xml_node(polylist_tag, "input"));
        checkXml(add_xml_attr_str(input_vertex_tag, "semantic", "VERTEX"));
        checkXml(add_xml_attr_str(input_vertex_tag, "source", vertex_id));
        checkXml(add_xml_attr_int(input_vertex_tag, "offset", 0));

        if (normal_id!=NULL) {
            tXML* input_normal_tag = checkXml(add_xml_node(polylist_tag, "input"));
            checkXml(add_xml_attr_str(input_normal_tag, "semantic", "NORMAL"));
            checkXml(add_xml_attr_str(input_normal_tag, "source", normal_id));
            checkXml(add_xml_attr_int(input_normal_tag, "offset", 0));
        }
    
        if (texcrd_id!=NULL) {
            tXML* input_uvmap_tag = checkXml(add_xml_node(polylist_tag, "input"));
            checkXml(add_xml_attr_str(input_uvmap_tag, "semantic", "TEXCOORD"));
            checkXml(add_xml_attr_str(input_uvmap_tag, "source", texcrd_id));
            checkXml(add_xml_attr_int(input_uvmap_tag, "offset", 0));
        }
    
        tXML* vcount_tag = checkXml(add_xml_node(polylist_tag, "vcount"));
        if (contentArea(vcount_tag, facet->num_polygon*10)) {          // 1データ 10桁の領域．予め確保した方が早い．
            for (int i=0; i<facet->num_polygon; i++) {
                checkXml(append_xml_content_node(vcount_tag, itostr(shelldata->num_vcount)));
            }
        }

        tXML* p_data_tag = checkXml(add_xml_node(polylist_tag, "p"));
        if (contentArea(p_data_tag, shelldata->num_vcount*10)) {        // 1データ 10桁の領域．予め確保した方が早い．
            for (int i=0; i<facet->num_polygon; i++) {
                int n = i*shelldata->num_vcount;
                for (int j=0; j<shelldata->num_vcount; j++) {
                    checkXml(append_xml_content_node(p_data_tag, itostr(facet->data_index[n+j] + pnum)));
                }
                checkXml(append_xml_content_node(p_data_tag, ""));
            }
        }

        pnum += facet->num_vertex;
        facet = facet->next;
    }
    return;
}


/**
テクスチャの image 要素を追加する．同じ ID の要素が既にある場合は追加しない．

@param  fn  画像のファイル名
@return image 要素の ID．要 %free()（C の関数）．fn が NULL の場合は NULL
*/
char*  ColladaXML::addImage(const char* fn)
{
    if (fn==NULL) return NULL;

    Buffer file_name = make_Buffer_str(fn);
    if (checkBuf(file_name)) canonical_filename_Buffer(&file_name, TRUE);
    Buffer file_id = replace_sBuffer_str(file_name, ".", "_");
    checkBuf(file_id);

    bool exist_same_image = existSameID(library_images_tag, "<library_images><image>", _tochar(file_id.buf));
    if (!exist_same_image) {
        tXML* image_tag = checkXml(add_xml_node(library_images_tag, "image"));
        checkXml(add_xml_attr_str(image_tag, "id",   _tochar(file_id.buf)));
        checkXml(add_xml_attr_str(image_tag, "name", _tochar(file_id.buf)));
        checkXml(add_xml_attr_int(image_tag, "height", 0));
        checkXml(add_xml_attr_int(image_tag, "width",  0));

        tXML* init_from_tag = checkXml(add_xml_node(image_tag, "init_from"));
        checkXml(append_xml_content_node(init_from_tag, _tochar(file_name.buf)));
    }

    free_Buffer(&file_name);
    return _tochar(file_id.buf);
}


/**
material 要素を追加する．

@param  material_id  マテリアルの ID
@return 対応する effect 要素の URL（先頭に # が付く）．要 %free()（C の関数）．material_id が NULL の場合は NULL
*/
char*  ColladaXML::addMaterial(const char* material_id)
{
    if (material_id==NULL) return NULL;

    Buffer material_url = make_Buffer_str("#");

    checkBuf(material_url);
    checkCat(cat_s2Buffer(material_id, &material_url));
    checkCat(cat_s2Buffer("_URL", &material_url));

    tXML* material_tag = checkXml(add_xml_node(library_materials_tag, "material"));
    checkXml(add_xml_attr_str(material_tag, "id", material_id));
    tXML* instance_effect_tag = checkXml(add_xml_node(material_tag, "instance_effect"));
    checkXml(add_xml_attr_str(instance_effect_tag, "url", _tochar(material_url.buf)));

    return _tochar(material_url.buf);
}


/**
effect 要素を追加する．

@param  material_url  addMaterial() で得た URL
@param  file_id       addImage() で得た ID
@param  mparam        マテリアルのパラメータ
@return 作成した profile 要素．bump map を加える時は addExtraBumpmap() に渡す．引数が NULL の場合は NULL
*/
tXML*  ColladaXML::addEffect(const char* material_url, const char* file_id, MaterialParam mparam)
{
    if (material_url==NULL || file_id==NULL) return NULL;

    Buffer fid = make_Buffer_str(file_id);
    Buffer srf = make_Buffer_str(file_id);
    Buffer smp = make_Buffer_str(file_id);
    checkBuf(fid); checkBuf(srf); checkBuf(smp);

    Buffer randomstr = make_Buffer_randomstr(5);

    checkBuf(randomstr);
    checkCat(cat_s2Buffer("-", &srf));
    checkCat(cat_s2Buffer("-", &smp));
    checkCat(cat_s2Buffer(randomstr.buf, &srf));
    checkCat(cat_s2Buffer(randomstr.buf, &smp));
    checkCat(cat_s2Buffer("-surface", &srf));
    checkCat(cat_s2Buffer("-sampler", &smp));
    free_Buffer(&randomstr);

    tXML* effect_tag = checkXml(add_xml_node(library_effects_tag, "effect"));
    checkXml(add_xml_attr_str(effect_tag, "id", material_url+1));
    tXML* profile_tag = checkXml(add_xml_node(effect_tag, "profile_COMMON"));

    if (!isBlankTexture(mparam.getTextureName())) {
        tXML* newparam_tag = checkXml(add_xml_node(profile_tag, "newparam"));
        checkXml(add_xml_attr_str(newparam_tag, "sid", _tochar(srf.buf)));
        tXML* surface_tag = checkXml(add_xml_node(newparam_tag, "surface"));
        checkXml(add_xml_attr_str(surface_tag, "type", "2D"));
        tXML* init_from_tag = checkXml(add_xml_node(surface_tag, "init_from"));
        checkXml(append_xml_content_node(init_from_tag, _tochar(fid.buf)));

        newparam_tag = checkXml(add_xml_node(profile_tag, "newparam"));
        checkXml(add_xml_attr_str(newparam_tag, "sid", _tochar(smp.buf)));
        tXML* sample_tag = checkXml(add_xml_node(newparam_tag, "sampler2D"));
        tXML* source_tag = checkXml(add_xml_node(sample_tag, "source"));
        checkXml(append_xml_content_node(source_tag, _tochar(srf.buf)));
    }

    tXML* technique_tag = checkXml(add_xml_node(profile_tag, "technique"));
    checkXml(add_xml_attr_str(technique_tag, "sid", "common"));
    tXML* phong_tag = checkXml(add_xml_node(technique_tag, "phong"));

    // emission (glow)
    if (mparam.isSetGlow()) {
        tXML* emission_tag = checkXml(add_xml_node(phong_tag, "emission"));
        tXML* color_tag = checkXml(add_xml_node(emission_tag, "color"));
        for (int i=0; i<3; i++) checkXml(append_xml_content_node(color_tag, numToStr(mparam.getGlow())));
        checkXml(append_xml_content_node(color_tag, "1.0"));   // alpha
    }

    // ambient (bright)
    if (mparam.isSetBright()) {
        tXML* ambient_tag = checkXml(add_xml_node(phong_tag, "ambient"));
        tXML* color_tag = checkXml(add_xml_node(ambient_tag, "color"));
        for (int i=0; i<3; i++) checkXml(append_xml_content_node(color_tag, numToStr(mparam.getBright())));
        checkXml(append_xml_content_node(color_tag, "1.0"));   // alpha
    }

    // diffuse
    tXML* diffuse_tag = NULL;
    if (!isBlankTexture(mparam.getTextureName())) {
        diffuse_tag = checkXml(add_xml_node(phong_tag, "diffuse"));
        tXML* texture_tag = checkXml(add_xml_node(diffuse_tag, "texture"));
        checkXml(add_xml_attr_str(texture_tag, "texture",  _tochar(smp.buf)));
        checkXml(add_xml_attr_str(texture_tag, "texcoord", _tochar(fid.buf)));
    }

    // color
    if (mparam.texture.isSetColor()) {
        bool no_texture = true;
        if (diffuse_tag!=NULL) no_texture = false;
        //
        if (no_texture || forUnity5) {
            // テクスチャがない場合 または Unity5 の場合は <diffuse>を新しく作成．
            // テクスチャが存在 かつ Unity5 の場合は カラーを読むために必要．
            // ただし，Unity2022, Unity2023 はカラーを読まない（たぶん）．
            diffuse_tag = checkXml(add_xml_node(phong_tag, "diffuse"));
        }
        //
        tXML* color_tag = checkXml(add_xml_node(diffuse_tag, "color"));
        //add_xml_attr_str(color_tag, "sid", "diffuse");
        for (int i=0; i<4; i++) {
            double col = mparam.texture.getColor(i);
            if (forUnity && col==0.0) col = 0.0001;
            checkXml(append_xml_content_node(color_tag, numToStr(col)));
        }
    }

    // transparency (alpha channel) 
    if (mparam.isTransparency()) {
        //double alpha = Min(mparam.getTransparent(), mparam.texture.getColor(3));
        double alpha = mparam.texture.getColor(3);
        if (forUnity && alpha<0.01) alpha = 0.01;
        tXML* transparency_tag = checkXml(add_xml_node(phong_tag, "transparency"));
        tXML* transfloat_tag   = checkXml(add_xml_node(transparency_tag, "float"));
        checkXml(append_xml_content_node(transfloat_tag, numToStr(alpha)));
    }

    // specular map & shininess 
    if (mparam.isSetShininess()) {
        tXML* specular_tag = checkXml(add_xml_node(phong_tag, "specular"));
        tXML* color_tag = checkXml(add_xml_node(specular_tag, "color"));
        for (int i=0; i<4; i++) checkXml(append_xml_content_node(color_tag, numToStr(mparam.specmap.getColor(i))));
        //
        tXML* shininess_tag = checkXml(add_xml_node(phong_tag, "shininess"));
        tXML* shinfloat_tag = checkXml(add_xml_node(shininess_tag, "float"));
        checkXml(append_xml_content_node(shinfloat_tag, numToStr(mparam.getShininess())));
    }

    free_Buffer(&fid);
    free_Buffer(&srf);
    free_Buffer(&smp);

    return profile_tag;
}


void  ColladaXML::addExtraBumpmap(tXML* profile_tag, const char* bump_id)
{
    if (profile_tag==NULL || bump_id==NULL) return;

    Buffer fid = make_Buffer_str(bump_id);
    Buffer srf = make_Buffer_str(bump_id);
    Buffer smp = make_Buffer_str(bump_id);
    checkBuf(fid); checkBuf(srf); checkBuf(smp);

    Buffer randomstr = make_Buffer_randomstr(5);

    checkBuf(randomstr);
    checkCat(cat_s2Buffer("-", &srf));
    checkCat(cat_s2Buffer("-", &smp));
    checkCat(cat_s2Buffer(randomstr.buf, &srf));
    checkCat(cat_s2Buffer(randomstr.buf, &smp));
    checkCat(cat_s2Buffer("-surface", &srf));
    checkCat(cat_s2Buffer("-sampler", &smp));
    free_Buffer(&randomstr);

    tXML* newparam_tag = checkXml(insert_xml_node(profile_tag, "newparam"));
    checkXml(add_xml_attr_str(newparam_tag, "sid", _tochar(smp.buf)));
    tXML* sample_tag = checkXml(add_xml_node(newparam_tag, "sampler2D"));
    tXML* source_tag = checkXml(add_xml_node(sample_tag, "source"));
    checkXml(append_xml_content_node(source_tag, _tochar(srf.buf)));

    newparam_tag = checkXml(insert_xml_node(profile_tag, "newparam"));
    checkXml(add_xml_attr_str(newparam_tag, "sid", _tochar(srf.buf)));
    tXML* surface_tag = checkXml(add_xml_node(newparam_tag, "surface"));
    checkXml(add_xml_attr_str(surface_tag, "type", "2D"));
    tXML* init_from_tag = checkXml(add_xml_node(surface_tag, "init_from"));
    checkXml(append_xml_content_node(init_from_tag, _tochar(fid.buf)));

    tXML* technique_tag = get_xml_node_bystr(profile_tag, "<technique>");
    tXML* extra_tag = checkXml(add_xml_node(technique_tag, "extra"));
    tXML* techbump_tag = checkXml(add_xml_node(extra_tag, "technique"));
    checkXml(add_xml_attr_str(techbump_tag, "profile", "BumpMap"));
    tXML* bump_tag = checkXml(add_xml_node(techbump_tag, "bump"));

    tXML* texture_tag = checkXml(add_xml_node(bump_tag, "texture"));
    checkXml(add_xml_attr_str(texture_tag, "texture",  _tochar(smp.buf)));
    checkXml(add_xml_attr_str(texture_tag, "texcoord", _tochar(fid.buf)));

    free_Buffer(&fid);
    free_Buffer(&srf);
    free_Buffer(&smp);

    return;
}


/**
 Scene への配置（位置，サイズ，回転，コライダー, Joints_data）
*/
// a の最新の行列から成分 (computeComponents()) を計算できるか．位置合わせの変換は成分 (execRotationScale()，setShift()) を使うので，
// 積の前に入力を調べる．computeComponents() と同じ条件を調べる: エラー状態でなく，16要素が有限で，第4行が (0, 0, 0, 1)，
// 列の長さ (VectorNorm3()) が JBXL_EPS 以上で有限，列を正規化した行列の行列式の絶対値が JBXL_EPS 以上 (退化していない)．
// （以前は保持している行列の要素を直接調べ，第4行を調べていなかった．）
static bool  _dae_affine_components_ok(AffineTrans<double>& a)
{
    double m[4][4], len[3], c[3][3];
    if (!a.isAffineMatrix()) return false;      // エラー状態，有限でない，第4行が (0, 0, 0, 1) でない
    if (!a.getLatestMatrix(m)) return false;
    for (int j=0; j<3; j++) {
        len[j] = VectorNorm3(m[0][j], m[1][j], m[2][j]);
        if (!(len[j]>=JBXL_EPS) || !std::isfinite(len[j])) return false;
        for (int i=0; i<3; i++) c[i][j] = m[i][j]/len[j];
    }
    double det = c[0][0]*(c[1][1]*c[2][2]-c[1][2]*c[2][1]) - c[0][1]*(c[1][0]*c[2][2]-c[1][2]*c[2][0]) + c[0][2]*(c[1][0]*c[2][1]-c[1][1]*c[2][0]);
    return std::isfinite(det) && fabs(det)>=JBXL_EPS;
}


/**
SHELL を配置する node 要素を visual_scene に追加する．

@param  geometry_id    addGeometry() で得た ID
@param  controller_id  addController() で得た ID．スキンが無い場合は NULL
@param  shelldata      SHELL のデータ
@param  collider       コライダーを付けるか
@param  skin_joint  スキンのジョイントのデータ
*/
void  ColladaXML::addScene(const char* geometry_id, char* controller_id, MeshObjectData* shelldata, bool collider, SkinJointData* skin_joint)
{
    if ((geometry_id==NULL && controller_id==NULL) || shelldata==NULL) return;

    bool local_affine = true;
    AffineTrans<double> affine;
    if (shelldata->affineTrans!=NULL) {
        local_affine = false;
        affine.free();
        affine = *(shelldata->affineTrans);
        //
        if (affineTrans==NULL) {
            affineTrans = new AffineTrans<double>();
            affineTrans->setShift(affine.getShift());
        }
    }
    // shelldata->affineTrans が NULL の場合，affine はコンストラクタで単位変換になっている．
    // ここで init() を呼ぶと，コンストラクタの確保した行列が解放されずに残るので，呼ばない．

    Vector<double> pelvis = Vector<double>(0.0, 0.0, 1.067);
    // joints
    if (this->has_joints && this->visual_scene_tag!=NULL) {
        char buf[LNAME];
        memset(buf, 0, LNAME);
        buf[0] = '"';

        int pelvis_num = -1;
        int num_joints = skin_joint->joint_names.get_size();
        for (int jnt=0; jnt<num_joints; jnt++) {
            const char* joint_name = (const char*)skin_joint->joint_names.get_value(jnt);
            if (joint_name!=NULL) {
                int len = (int)strlen(joint_name);
                if (len>LNAME-3) {      // '"' + 名前 + '"' + '\0' が buf に収まらない
                    PRINT_MESG("ERROR: ColladaXML::addScene: Joint name (%s) is too long!\n", joint_name);
                    continue;
                }
                memcpy(buf + 1, joint_name, len);
                buf[len + 1] = '"';
                buf[len + 2] = '\0';

                tXML* node_tag = get_xml_attr_node(this->joints_template_tag, "name", (const char*)buf);
                if (skin_joint->alt_inverse_bind[jnt].is_error()) {     // 行列を確保できなかった (要素が失われている)
                    PRINT_MESG("ColladaXML::addScene: ERROR: joint matrix of %s is invalid (no more memory).\n", joint_name);
                    xml_error = true;
                }
                if (node_tag!=NULL) {
                    tXML* matrix_tag = node_tag->next;
                    for (int i=1; i<=4; i++) {
                        for (int j=1; j<=4; j++) {
                            double element = skin_joint->alt_inverse_bind[jnt].element(i, j);
                            if (i==1 && j==1) checkXml(set_xml_content_node(matrix_tag, numToStr(element)));                // 最初にタグを生成
                            else           checkXml(append_xml_content_node(matrix_tag, numToStr(element)));
                        }
                    }
                }
                else {
                    PRINT_MESG("ERROR: ColladaXML::addScene: Joint (%s) is not found in Joints template file!\n", joint_name);
                }
                // Pelvis の座標
                if (!strcasecmp(joint_name, "mPelvis")) {
                    pelvis.x = skin_joint->alt_inverse_bind[jnt].element(1, 4);
                    pelvis.y = skin_joint->alt_inverse_bind[jnt].element(2, 4);
                    pelvis.z = skin_joint->alt_inverse_bind[jnt].element(3, 4);
                    pelvis_num = jnt;
                }
            }
        }

        // joints_template の結合
        if (!this->added_joints_xml && this->has_joints) {
            tXML* jtemp = this->joints_template_tag;
            if (jtemp->ldat.id==JBXL_STATE_ANCHOR) {
                this->joints_template_tag = this->joints_template_tag->next;
                del_xml_node(&jtemp);
            }
            if (this->visual_scene_tag->next==NULL) add_tTree_node(this->visual_scene_tag, this->joints_template_tag);
            else                                 insert_tTree_node(this->visual_scene_tag, this->joints_template_tag);
            this->added_joints_xml = true;
        }

        //**********************************************************************************
        // jointの位置合わせ用変換行列を計算
        if (pelvis_num >= 0 && (!_dae_affine_components_ok(skin_joint->inverse_bind[pelvis_num]) || !_dae_affine_components_ok(skin_joint->bind_shape))) {
            // 特異な行列からは位置合わせの成分を計算できないので，積の前に調べる
            PRINT_MESG("ERROR: ColladaXML::addScene: inverse_bind of mPelvis or bind_shape is not finite or singular. the DAE is not output.\n");
            this->xml_error = true;
        }
        else if (pelvis_num >= 0) {
            AffineTrans<double> joint_space = skin_joint->inverse_bind[pelvis_num] * skin_joint->bind_shape;
            bool inv_ok = false;
            AffineTrans<double> joint_trans = joint_space.getInverseAffine(&inv_ok);
            // 逆変換できない (特異，有限でない，積の行列を確保できない (エラー状態)) 場合，及び逆変換の成分を計算できない
            // (行列の方が新しいまま) 場合は，位置合わせの変換が作れないので，誤った配置の DAE を出力しない (xml_error)．
            // エラーの後は，無効な成分を使う処理を続けない．
            if (!inv_ok || joint_trans.is_changed_matrix()) {
                PRINT_MESG("ERROR: ColladaXML::addScene: matrix of mPelvis (inverse_bind * bind_shape) is not finite or singular, or no more memory. the DAE is not output.\n");
                this->xml_error = true;
            }
            else {
                Vector<double> shift = joint_trans.execRotationScale(pelvis);
                joint_trans.setShift(joint_trans.getShift() - shift);
                affineSkeleton.free();
                affineSkeleton = affine * joint_trans;      // Joint -> Real の Affine変換
                // 積の行列を確保できない (エラー状態) 場合と，積の成分を計算できない場合は，setJointLocationMatrix() の
                // computeMatrix() が古い成分から行列を作り直すので出力しない
                if (affineSkeleton.is_error() || affineSkeleton.is_changed_matrix()) {
                    PRINT_MESG("ERROR: ColladaXML::addScene: matrix of the skeleton is not finite or singular, or no more memory. the DAE is not output.\n");
                    this->xml_error = true;
                }
                else {
                    setJointLocationMatrix();
                }
            }
            //
            joint_space.free();
            joint_trans.free();
        }
    }

    //Buffer geometry_name = dup_Buffer(shelldata->data_name);
    Buffer geometry_name = dup_Buffer(shelldata->alt_name);
    if (shelldata->alt_name.buf!=NULL) checkBuf(geometry_name);     // 確保の失敗 (別の名前で出力しない)
    if (geometry_name.buf==NULL) geometry_name = make_Buffer_str(geometry_id + 1);
    checkBuf(geometry_name);
    //
    Buffer randomstr = make_Buffer_randomstr(8);
    checkBuf(randomstr);
    Buffer node_id = make_Buffer_str("#NODE_");
    checkBuf(node_id);
    checkCat(cat_Buffer(&randomstr, &node_id));

    tXML* node_tag = checkXml(add_xml_node(this->visual_scene_tag, "node"));
    checkXml(add_xml_attr_str(node_tag, "id",   _tochar(node_id.buf + 1)));
    checkXml(add_xml_attr_str(node_tag, "name", _tochar(geometry_name.buf)));
    checkXml(add_xml_attr_str(node_tag, "type", "NODE"));

    // Collider
    tXML* rigid_body_tag = NULL;
    tXML* instance_rigid_body_tag = NULL;
    if (collider) {
        rigid_body_tag = checkXml(add_xml_node(physics_model_tag, "rigid_body"));
        checkXml(add_xml_attr_str(rigid_body_tag, "sid",  _tochar(node_id.buf + 1)));
        checkXml(add_xml_attr_str(rigid_body_tag, "name", _tochar(geometry_name.buf)));
        //
        instance_rigid_body_tag = checkXml(add_xml_node(instance_physics_model_tag, "instance_rigid_body"));
        checkXml(add_xml_attr_str(instance_rigid_body_tag, "body",   _tochar(node_id.buf + 1)));
        checkXml(add_xml_attr_str(instance_rigid_body_tag, "target", _tochar(node_id.buf)));
    }
    free_Buffer(&randomstr);
    free_Buffer(&node_id);

    // 位置
    if (no_offset) affine.setShift(affine.getShift() - affineTrans->getShift());
    affine.computeMatrix();
    tXML* matrix_tag = checkXml(add_xml_node(node_tag, "matrix"));
    for (int i = 1; i <= 4; i++) {
        for (int j = 1; j <= 4; j++) {
            checkXml(append_xml_content_node(matrix_tag, numToStr(affine.element(i, j))));
        }
    }

    // Controller
    tXML* instance_tag = NULL;
    if (controller_id!=NULL) {
        instance_tag = checkXml(add_xml_node(node_tag, "instance_controller"));
        checkXml(add_xml_attr_str(instance_tag, "url", controller_id));
        //
        tXML* skeleton_tag = checkXml(add_xml_node(instance_tag, "skeleton"));
        checkXml(set_xml_content_node(skeleton_tag, "mPelvis"));
    }
    else {
        instance_tag = checkXml(add_xml_node(node_tag, "instance_geometry"));
        checkXml(add_xml_attr_str(instance_tag, "url", geometry_id));
    }

    tXML* bind_material_tag = checkXml(add_xml_node(instance_tag, "bind_material"));
    tXML* technique_common_tag = checkXml(add_xml_node(bind_material_tag, "technique_common"));
    
    tXML* instance_material_tag;
    MeshFacetNode* facet = shelldata->facet;
    while(facet!=NULL) {
        // material_id はテクスチャ名が無い場合に空になる．addGeometry() はその場合 material 属性を出力しない
        if (!facet->same_material && facet->material_id.buf!=NULL) {
            instance_material_tag = checkXml(add_xml_node(technique_common_tag, "instance_material"));
            checkXml(add_xml_attr_str(instance_material_tag, "symbol", _tochar(facet->material_id.buf + 1)));
            checkXml(add_xml_attr_str(instance_material_tag, "target", _tochar(facet->material_id.buf)));
        }
        facet = facet->next;
    }

    // Collider: physics_model
    if (collider) {
        technique_common_tag = checkXml(add_xml_node(rigid_body_tag, "technique_common"));
        tXML* dynamic_tag = checkXml(add_xml_node(technique_common_tag, "dynamic"));
        tXML* mass_tag    = checkXml(add_xml_node(technique_common_tag, "mass"));
        checkXml(add_xml_content_node(dynamic_tag, "false"));
        checkXml(add_xml_content_node(mass_tag, "0"));
        tXML* shape_tag   = checkXml(add_xml_node(technique_common_tag, "shape"));
        //
        if (controller_id!=NULL) {
            instance_tag = checkXml(add_xml_node(shape_tag, "instance_controller"));
            checkXml(add_xml_attr_str(instance_tag, "url", controller_id));
        }
        else {
            instance_tag = checkXml(add_xml_node(shape_tag, "instance_geometry"));
            checkXml(add_xml_attr_str(instance_tag, "url", geometry_id));
        }
    }

    //
    free_Buffer(&geometry_name);
    if (local_affine) affine.free();

    return;
}


bool  ColladaXML::existSameID(tXML* top, const char* tag, const char* id)
{
    bool ret = false;
    if (top==NULL || tag==NULL || id==NULL) return ret;

    tXML* xml = xml_parse((char*)tag);
    if (xml==NULL) {            // 確保の失敗．同じ ID を重複して追加しないように xml_error にする
        xml_error = true;
        return ret;
    }
    // 検索結果のリスト．altp は top の中のノードを借用しているだけなので，リストのノードだけを解放する．
    tList* lst = get_xml_node_list(top, xml);

    Buffer cmpid = make_Buffer_str("\"");
    checkCat(cat_s2Buffer(id, &cmpid));
    checkCat(cat_s2Buffer("\"", &cmpid));

    if (cmpid.buf!=NULL) {
        tList* lp = lst;        // 走査用．lst はリストの先頭として解放に使う
        while (lp!=NULL) {
            char* attr_id = xml_get_node_attr(lp->altp, "id");      // id 属性が無ければ NULL
            if (attr_id!=NULL && !strcmp(attr_id, _tochar(cmpid.buf))) {
                ret = true;
                break;
            }
            lp = lp->next;
        }
    }

    del_all_xml(&xml);
    del_tList(&lst);
    free_Buffer(&cmpid);

    return ret;
}


/**
bool  ColladaXML::outputFile(const char* fname, const char* path, int mode)

DAE ファイル (path + 正規化した fname，拡張子は .dae) を出力する．
XML の構築に失敗している場合 (xml_error．有限でない数値や逆行列の失敗を含む) は出力しない．
ファイルは SafeOutputFile で作成し，書き込み，フラッシュ，クローズがすべて成功した場合だけ確定する．
既存のファイルは置き換えるまで変更しない．失敗した場合は自分で作った不完全なファイルを削除する．

@param  fname  ファイル名
@param  path   出力先のディレクトリ．NULL の場合はカレントディレクトリ
@param  mode   XML の出力形式．XML_SPACE_FORMAT など
@retval true   出力した
@retval false  出力しなかった (xml_error，ファイル名が NULL，確保の失敗，ファイルの作成・書き込み・確定の失敗)
*/
bool  ColladaXML::outputFile(const char* fname, const char* path, int mode)
{
    if (fname==NULL) {
        PRINT_MESG("ColladaXML::outputFile: ERROR: file name is NULL.\n");
        return false;
    }
    if (this->xml_error) {          // XML の構築に失敗している．不完全な DAE は出力しない
        PRINT_MESG("ColladaXML::outputFile: ERROR: failed to build the XML tree. file is not output. (%s)\n", fname);
        return false;
    }

    char* packname = pack_head_tail_char(get_file_name(fname), ' ');
    if (packname==NULL) {
        PRINT_MESG("ColladaXML::outputFile: ERROR: no more memory. (%s)\n", fname);
        return false;
    }
    Buffer file_name = make_Buffer_bystr(packname);
    ::free(packname);
    if (file_name.buf==NULL) {
        PRINT_MESG("ColladaXML::outputFile: ERROR: no more memory. (%s)\n", fname);
        return false;
    }
    //
    canonical_filename_Buffer(&file_name, TRUE);
    if (file_name.buf[0]=='.') file_name.buf[0] = '_';

    Buffer out_path;
    if (path==NULL) out_path = make_Buffer_bystr("./");
    else            out_path = make_Buffer_bystr(path);
    if (out_path.buf==NULL || cat_Buffer(&file_name, &out_path)<0) {
        PRINT_MESG("ColladaXML::outputFile: ERROR: no more memory. (%s)\n", fname);
        free_Buffer(&file_name);
        free_Buffer(&out_path);
        return false;
    }
    change_file_extension_Buffer(&out_path, ".dae");
    //
    bool ret = false;
    SafeOutputFile out;
    FILE* fp = out.open((char*)out_path.buf);
    if (fp!=NULL) {
        ret = output_dae(fp, mode);
        if (!out.close()) ret = false;
        if (ret && !out.commit()) ret = false;
        if (!ret) PRINT_MESG("ColladaXML::outputFile: ERROR: File write Error! (%s)\n", (char*)out_path.buf);
    }
    else {
        PRINT_MESG("ColladaXML::outputFile: ERROR: File open Error! (%s)\n", (char*)out_path.buf);
    }

    free_Buffer(&file_name);
    free_Buffer(&out_path);
    return ret;
}


/**
bool  ColladaXML::output_dae(FILE* fp, int mode)

XML を fp に書く (従来の print_xml() と同じ内容．fp が NULL の場合は stderr)．fp は閉じない (所有権は変わらない)．
XML の文字列を作れない場合 (確保の失敗)，xml_error の場合，書き込みとフラッシュに失敗した場合 (ferror()) は false．

@param  fp    出力先
@param  mode  XML の出力形式．XML_SPACE_FORMAT など
@retval true   出力した
@retval false  失敗した
*/
bool  ColladaXML::output_dae(FILE* fp, int mode)
{
    if (fp==NULL) fp = stderr;
    if (this->xml_error) return false;

    tXML* pp = this->xml_tag;
    if (pp!=NULL && pp->ldat.id==XML_ANCHOR_NODE) pp = pp->next;
    if (pp==NULL) return false;

    Buffer buf = xml_inverse_parse(pp, mode);
    if (buf.buf==NULL) {
        PRINT_MESG("ColladaXML::output_dae: ERROR: failed to generate the XML text.\n");
        return false;
    }
    size_t len = strlen((const char*)buf.buf);
    bool ok = (len==0 || fwrite(buf.buf, 1, len, fp)==len);
    free_Buffer(&buf);
    if (fflush(fp)!=0 || ferror(fp)) ok = false;
    return ok;
}


/**
char*  ColladaXML::numToStr(double v)

出力する数値を有効桁数 JBXL_COLLADA_REAL_PREC (9桁) 以上の文字列 (snprint_real() の "%.*g"．小数点はロケールに依らず '.') にする．
DAE の float_array 等は xs:double なので，指数表記も書ける．9桁は float の値を一意に表せる桁数 (頂点等の float を元にした値は
float に戻せる．読み込む側 (Unity 等) は通常 float で使う)．値は double (行列の積等) のまま丸める．
絶対値が 1000 以上の値は，以前の "%f" (小数点以下 6桁) より絶対精度が悪くならないように，小数点以下 6桁を含む桁数にする (最大 17桁)．
（以前は dtostr() の "%f" (小数点以下 6桁) だったので，小さな値の精度が失われ，ロケールによっては小数点が ',' になっていた）
有限でない値 (NaN，Inf) は DAE に書けないので，xml_error を立てて (最初の1回だけ表示する) DAE を出力しない．
値を 0 や単位行列等に置き換えて出力することはしない．戻り値は内部の静的な領域 (free しない．次の呼出しで上書きされる)．
*/
char*  ColladaXML::numToStr(double v)
{
    static char num[LEN_REAL*2];
    int prec = JBXL_COLLADA_REAL_PREC;
    if (std::isfinite(v) && fabs(v)>=1000.0) {          // 整数部の桁数 + 小数点以下 6桁
        int e = (int)floor(log10(fabs(v)));
        prec = Min(Max(e + 7, JBXL_COLLADA_REAL_PREC), 17);
    }
    if (!std::isfinite(v) || snprint_real(num, LEN_REAL*2, v, prec)<0) {
        if (!this->xml_error) PRINT_MESG("ColladaXML: ERROR: value is not finite. the DAE is not output.\n");
        this->xml_error = true;
        return dtostr(v);
    }
    return num;
}


/**
bool  ColladaXML::hasPelvisJoint(SkinJointData* skin_joint)

スキンのジョイントに mPelvis があるか．addScene() の判定と同じく，名前の大文字小文字は区別しない．

@param  skin_joint  スキンのジョイントのデータ．NULL の場合は false を返す
@retval true   mPelvis がある
@retval false  mPelvis が無い
*/
bool  ColladaXML::hasPelvisJoint(SkinJointData* skin_joint)
{
    if (skin_joint==NULL) return false;

    int num_joints = skin_joint->joint_names.get_size();
    for (int jnt=0; jnt<num_joints; jnt++) {
        const char* joint_name = (const char*)skin_joint->joint_names.get_value(jnt);
        if (joint_name!=NULL && !strcasecmp(joint_name, "mPelvis")) return true;
    }
    return false;
}


/**
void  ColladaXML::setJointLocationMatrix(void)
*/
void  ColladaXML::setJointLocationMatrix(void)
{
    if (!this->has_joints) return;

    // 検索パターンのパースの失敗 (確保の失敗) は，見つからない場合と区別して xml_error にする (行列の無い DAE を出力しない)
    tXML* pattern = xml_parse((char*)"<library_visual_scenes><visual_scene><node><matrix>");
    if (pattern==NULL || pattern->state<0) {
        if (pattern!=NULL) del_all_xml(&pattern);
        PRINT_MESG("ColladaXML::setJointLocationMatrix: ERROR: no more memory.\n");
        xml_error = true;
        return;
    }
    tXML* avatar_tag = get_xml_node(collada_tag, pattern);
    del_all_xml(&pattern);
    if (avatar_tag!=NULL) {
        if (no_offset) affineSkeleton.setShift(affineSkeleton.getShift() - affineTrans->getShift());
        affineSkeleton.computeMatrix();
        //
        for (int i=1; i<=4; i++) {
            for (int j=1; j<=4; j++) {
                double element = affineSkeleton.element(i, j);
                if (i==1 && j==1) checkXml(set_xml_content_node(avatar_tag, numToStr(element)));        // 最初にタグを生成
                else           checkXml(append_xml_content_node(avatar_tag, numToStr(element)));
            }
        }
    }
    return;
}


void  ColladaXML::deleteJoint(tXML* delete_tag)
{
    if (delete_tag==NULL) return;

    if (delete_tag->next!=NULL) {
        tXML* next = delete_tag->next;
        while (next->esis!=NULL) next = next->esis;

        if (next->ysis!=NULL) {
            if (!strcasecmp((char*)next->ysis->ldat.key.buf, "extra")) {
                tXML* ysis = next->ysis;
                del_xml(&ysis);
            }
        }
        if (!strcasecmp((char*)next->ldat.key.buf, "matrix")) {
            del_xml(&next);
        }
    } 
    del_xml_node(&delete_tag);
}


// <matrix> のデータが空の Joint を削除する．
void  ColladaXML::deleteNousedJoints(tXML* delete_tag)
{
    if (delete_tag==NULL) return;

    if (!strcasecmp((char*)delete_tag->ldat.key.buf, "matrix")) {
        if (delete_tag->next==NULL) {
            if (delete_tag->prev!=NULL) delete_tag->prev->ctrl = TREE_DELETE_NODE;
        }
    }

    if (delete_tag->next!=NULL) {
        deleteNousedJoints(delete_tag->next);
    }
    if (delete_tag->ysis!=NULL) {
        deleteNousedJoints(delete_tag->ysis);
    }

    if (delete_tag->ctrl == TREE_DELETE_NODE) {
        deleteJoint(delete_tag);
    }
}


// joints_name にあるジョイントを削除する．
// 未使用
/**
ジョイントの名前の一覧にある node 要素を，top_tag の下から 1つずつ取り除く．

@param  top_tag      検索を始めるノード
@param  joints_name  取り除くジョイントの名前のリスト．key に名前を入れる
*/
void  ColladaXML::deleteListJoints(tXML* top_tag, tList* joints_name)
{
    if (top_tag==NULL) return;

    char buf[LNAME];
    memset(buf, 0, LNAME);
    buf[0] = '"';

    tList* lp = joints_name;
    while (lp!=NULL) {
        char* jname = (char*)lp->ldat.key.buf;
        int len = jname!=NULL ? (int)strlen(jname) : 0;
        if (len<=0 || len>LNAME-3) {    // '"' + 名前 + '"' + '\0' が buf に収まらない
            lp = lp->next;
            continue;
        }
        memcpy(buf + 1, jname, len);
        buf[len + 1] = '"';
        buf[len + 2] = '\0';
        tXML* del_tag = get_xml_attr_node(top_tag, "name", (const char*)buf);
        //
        deleteJoint(del_tag);
        //
        lp = lp->next;
    }
    return;
}
    


////////////////////////////////////////////////////////////////////////////////
// for UNITY4

/**
原点の位置を示す空の node 要素を追加する．addCenterScene() を呼び出す．

*/
void  ColladaXML::addCenterObject(void)
{
    addCenterScene();
    return;
}


//
/**
原点の位置を示す空の node 要素を visual_scene に追加する．

*/
void  ColladaXML::addCenterScene(void)
{
    tXML* node_tag = checkXml(add_xml_node(this->visual_scene_tag, "node"));
    checkXml(add_xml_attr_str(node_tag, "id",   "#NODE_DUMMY"));
    checkXml(add_xml_attr_str(node_tag, "name", "center_origin"));
    checkXml(add_xml_attr_str(node_tag, "type", "NODE"));

    // 回転行列
    AffineTrans<double> affine;
    affine.computeMatrix();
    tXML* matrix_tag = checkXml(add_xml_node(node_tag, "matrix"));
    for (int i=1; i<=4; i++) {
        for (int j=1; j<=4; j++) {
            checkXml(append_xml_content_node(matrix_tag, numToStr(affine.element(i, j))));
        }
    }
    affine.free();

    return;
}

