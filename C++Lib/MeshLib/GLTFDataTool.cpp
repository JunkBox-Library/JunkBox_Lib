/**
@brief    GLTF用 ツール
@file     GLTFDataTool.cpp
@author   Fumi.Iseki (C)
*/

#include  <algorithm>
#include  <cmath>
#include  <cfloat>
#include  <map>
#include  <new>
#include  "GLTFDataTool.h"


using namespace jbxl;


///////////////////////////////////////////////////////////////////////////////////////////////////
// Class GLTFShellNode
//

void  GLTFShellNode::init(void)
{
    this->shell_indexes  = 0;
    this->shell_vertexes = 0;
    this->collider       = true;

    this->num_facets     = 0;
    this->facet_index    = NULL;
    this->facet_vertex   = NULL;

    this->vi             = NULL;
    this->vv             = NULL;
    this->vn             = NULL;
    this->vu             = NULL;
    this->vj             = NULL;
    this->vw             = NULL;
    this->num_joints     = 0;
    this->vm             = NULL;

    this->next           = NULL;
    return;
}


void  GLTFShellNode::free(void)
{
    if (this->facet_index !=NULL) ::free(this->facet_index);
    if (this->facet_vertex!=NULL) ::free(this->facet_vertex);
    this->facet_index  = NULL;
    this->facet_vertex = NULL;

    if (this->vi!=NULL) ::free(this->vi);
    this->vi = NULL;
    // vv, vn, vu, vj, vw はクラス型の配列なので new[] で確保している
    deleteArrayNull(this->vv);
    deleteArrayNull(this->vn);
    deleteArrayNull(this->vu);
    deleteArrayNull(this->vj);
    deleteArrayNull(this->vw);

    if (this->vm!=NULL) ::free(this->vm);
    this->vm = NULL;
    this->num_joints = 0;

    this->delete_next();
}


void  GLTFShellNode::delete_next(void)
{
    if (next==NULL) return;

    GLTFShellNode* _next = this->next;
    while (_next!=NULL) {
        GLTFShellNode* _curr_node = _next;
        _next = _next->next;
        _curr_node->next = NULL;
        delete(_curr_node);
    }
    this->next = NULL;
}



///////////////////////////////////////////////////////////////////////////////////////////////////
// Class GLTFData
//

GLTFData::~GLTFData(void)
{
    DEBUG_MODE PRINT_MESG("GLTFData::DESTRUCTOR:\n");
    this->free();
}


void  GLTFData::init(void)
{
    //this->bin_mode          = JBXL_GLTF_BIN_AOS;
    this->bin_mode          = JBXL_GLTF_BIN_SOA;
    //this->bin_seq           = false;
    this->bin_seq           = true;

    this->gltf_name         = init_Buffer();
    this->alt_name          = init_Buffer();
    this->phantom_out       = true;
    this->no_offset         = false;
    this->glb_out           = false;
    this->tree_alpha_mask   = false;
    this->center            = Vector<double>(0.0, 0.0, 0.0);

    this->has_joints        = false;
    this->has_skeleton_node = false;
    this->joints_list       = NULL;

    this->forUnity          = true;
    this->forUE             = false;
    this->engine            = JBXL_3D_ENGINE_UNITY;

    this->image_list        = new_tList_anchor_node();
    this->material_list     = new_tList_anchor_node();

    this->affineRoot.reset();           // コンストラクタ（または前回）の行列を解放してから単位変換にする．affineRoot は GLTFData が所有する

    this->bin_buffer        = init_Buffer();
    this->bin_offset        = 0;
    //this->matrix_buffer     = init_Buffer();
    //this->matrix_offset     = 0;

    this->shell_no          = 0;
    this->node_no           = 0;
    this->mesh_no           = 0;
    this->mesh_prim_no      = 0;
    this->skin_no           = 0;
    this->view_no           = 0;
    this->accessor_no       = 0;
    this->material_no       = 0;
    this->image_no          = 0;

    this->num_joints        = 0;
    this->node_offset       = 0;
    this->joint_offset      = 0;

    this->json_data         = NULL;
    this->scenes            = NULL;
    this->scenes_name       = NULL;
    this->scenes_nodes      = NULL;
    this->nodes             = NULL;
    this->meshes            = NULL;
    this->skins             = NULL;
    this->buffers           = NULL;
    this->buffviews         = NULL;
    this->accessors         = NULL;
    this->materials         = NULL;
    this->textures          = NULL;
    this->images            = NULL;

    this->nodes_children    = NULL;

    this->shellNode         = NULL;

    this->data_error        = false;

    this->skeletons.clear();
    this->joints_templates.clear();
    this->joints_template_no = -1;
    this->skin_joints.clear();
    this->shell_skin.skin     = NULL;
    this->shell_skin.skeleton = -1;
    this->shell_skin.joints.clear();

    initGLTF();
}


void  GLTFData::free(void)
{
    free_Buffer(&(this->gltf_name));
    free_Buffer(&(this->alt_name));
    //free_Buffer(&(this->matrix_buffer));
    free_Buffer(&(this->bin_buffer));

    del_tList(&(this->image_list));
    del_tList(&(this->material_list));
    del_json(&(this->json_data));

    if (this->shellNode!=NULL) {
        delete(this->shellNode);    // デストラクタが free() で自分の配列と後続のノードを解放する (delete_next() だけでは先頭が残る)
        this->shellNode = NULL;
    }

    if (this->joints_list!=NULL) del_tList(&this->joints_list);
    this->joints_list = NULL;       // unnecessary. just to be sure

    this->skeletons.clear();
    this->joints_templates.clear();
    this->joints_template_no = -1;
    this->skin_joints.clear();
    this->shell_skin.joints.clear();

    this->affineRoot.free();
}


void  GLTFData::setEngine(int e)
{
    this->setUnity(false);
    this->setUE(false);
    //
    this->engine = e;
    if (e==JBXL_3D_ENGINE_UNITY)   this->setUnity(true);
    else if (e==JBXL_3D_ENGINE_UE) this->setUE(true);

    return;
}


void  GLTFData::initGLTF(void)
{
    char asset[] = "{\"asset\": {\"copyright\", \"generator\", \"version\"}}";
    this->json_data = json_parse(asset, 99);

    tJson* temp;
    temp = search_double_key_json(this->json_data, "asset", "copyright", FALSE);
    if (temp!=NULL) json_set_str_val(temp, JBXL_GLTF_COPYRIGHT);
    temp = search_double_key_json(this->json_data, "asset", "generator", FALSE);
    if (temp!=NULL) json_set_str_val(temp, JBXL_GLTF_GENERATOR);
    temp = search_double_key_json(this->json_data, "asset", "version", FALSE);
    if (temp!=NULL) json_set_str_val(temp, JBXL_GLTF_VERSION);

    json_insert_parse(this->json_data, "{\"scene\":0}");
    this->scenes       = json_append_array_key(this->json_data, "scenes");
    this->scenes_name  = json_insert_parse(this->scenes, "{\"name\":\"\"}");  // 名前は addScenes() で設定する．初期値は空文字列
    this->scenes_nodes = json_append_array_key(this->scenes->next, "nodes");
    this->nodes        = json_append_array_key(this->json_data, "nodes");
    this->skins        = json_append_array_key(this->json_data, "skins");
    this->meshes       = json_append_array_key(this->json_data, "meshes");

    this->materials    = json_append_array_key(this->json_data, "materials");
    this->textures     = json_append_array_key(this->json_data, "textures");
    this->images       = json_append_array_key(this->json_data, "images");

    this->buffers      = json_append_array_key(this->json_data, "buffers");
    this->buffviews    = json_append_array_key(this->json_data, "bufferViews");
    this->accessors    = json_append_array_key(this->json_data, "accessors");
}


///////////////////////////////////////////////////////////////////////////////////
// Affine Transfer
//

// 4x4 行列のまま計算するための補助関数．Joint の計算で使う．
// （以前の AffineTrans の合成 (operator*) や逆変換 (getInverseAffine()) は成分を経由していたので，せん断を含む行列では近似に
// なっていた．現在は行列のまま計算するが，Joint の計算はこの補助関数のままにしている．）
// エラー状態 (行列を確保できず，要素が失われている) の場合は false（m は成分から作った行列）．
// 行列が無い場合 (free() の後など) は成分から作った行列．それ以外は保持している行列（以前と同じ）．有限かどうかは呼出し側で調べる．
static bool  _get_affine_matrix(AffineTrans<double>& a, double m[4][4])
{
    if (a.is_error() || !a._valid_matrix()) {
        a.getLatestMatrix(m);
        return !a.is_error();
    }
    for (int i=0; i<4; i++) {
        for (int j=0; j<4; j++) m[i][j] = a.element(i+1, j+1);
    }
    return true;
}


// 有限なアフィン行列 m の線形部分（左上の 3x3）が，glTF のノードの TRS（平行移動 * 回転 * スケール）で表せるか．
// TRS の線形部分は回転行列の各列をスケールした行列なので，長さが 0 でない列は互いに直交する（せん断を含まない）．
// スケール 0 の列（長さが JBXL_EPS 以下）は許す．直交は，列の内積の絶対値が 列の長さの積 * 1.0e-6 以下で判定する（丸め誤差の許容）．
static bool  _gltf_trs_matrix(const double m[4][4])
{
    double len[3];
    for (int j=0; j<3; j++) len[j] = sqrt(m[0][j]*m[0][j] + m[1][j]*m[1][j] + m[2][j]*m[2][j]);
    for (int a=0; a<3; a++) {
        if (len[a]<=JBXL_EPS) continue;
        for (int b=a+1; b<3; b++) {
            if (len[b]<=JBXL_EPS) continue;
            double dot = m[0][a]*m[0][b] + m[1][a]*m[1][b] + m[2][a]*m[2][b];
            if (fabs(dot) > 1.0e-6*len[a]*len[b]) return false;
        }
    }
    return true;
}


static void  _mul_matrix4(const double a[4][4], const double b[4][4], double c[4][4])
{
    double t[4][4];
    for (int i=0; i<4; i++) {
        for (int j=0; j<4; j++) {
            t[i][j] = 0.0;
            for (int k=0; k<4; k++) t[i][j] += a[i][k]*b[k][j];
        }
    }
    memcpy(c, t, sizeof(t));
}


// 全ての要素が有限か
static bool  _finite_matrix4(const double m[4][4])
{
    for (int i=0; i<4; i++) for (int j=0; j<4; j++) if (!std::isfinite(m[i][j])) return false;
    return true;
}


// 全ての要素が有限で，float に変換できる範囲 (絶対値が FLT_MAX 以下) か．float で出力する行列 (IBM，Armature) の検査
static bool  _float_matrix4(const double m[4][4])
{
    for (int i=0; i<4; i++) for (int j=0; j<4; j++) if (!std::isfinite(m[i][j]) || fabs(m[i][j])>(double)FLT_MAX) return false;
    return true;
}


// 有限で，float に変換できる範囲 (絶対値が FLT_MAX 以下) か．範囲外の値の float へのキャストは未定義動作になる
static bool  _float_value(double v)
{
    return std::isfinite(v) && fabs(v)<=(double)FLT_MAX;
}


// 部分ピボット選択付きの Gauss-Jordan 法．特異な場合 (ピボットの絶対値が JBXL_EPS 未満)，入力，演算の途中，結果のいずれかに
// 有限でない値がある場合は false (inv は変更しない)．NaN の比較は false になるので，ピボットの判定は「JBXL_EPS 以上でない」で行う．
static bool  _inv_matrix4(const double m[4][4], double inv[4][4])
{
    if (!_finite_matrix4(m)) return false;
    double a[4][8];
    for (int i=0; i<4; i++) {
        for (int j=0; j<4; j++) {
            a[i][j]   = m[i][j];
            a[i][j+4] = (i==j) ? 1.0 : 0.0;
        }
    }
    for (int c=0; c<4; c++) {
        int p = c;
        for (int r=c+1; r<4; r++) if (fabs(a[r][c])>fabs(a[p][c])) p = r;
        if (!(fabs(a[p][c])>=JBXL_EPS)) return false;
        if (p!=c) for (int j=0; j<8; j++) { double t = a[c][j]; a[c][j] = a[p][j]; a[p][j] = t;}
        double pv = a[c][c];
        for (int j=0; j<8; j++) {
            a[c][j] /= pv;
            if (!std::isfinite(a[c][j])) return false;
        }
        for (int r=0; r<4; r++) {
            if (r==c) continue;
            double f = a[r][c];
            if (f!=0.0) {
                for (int j=0; j<8; j++) {
                    a[r][j] -= f*a[c][j];
                    if (!std::isfinite(a[r][j])) return false;
                }
            }
        }
    }
    for (int i=0; i<4; i++) {
        for (int j=0; j<4; j++) inv[i][j] = a[i][j+4];
    }
    return true;
}


// IBM = inverse_bind[jnt] * bind_shape (UE の場合は * ue_trans) を行列のまま計算する．
// 行列がエラー状態 (確保の失敗) の場合は false．
static bool  _get_ibm_matrix(SkinJointData* skin_joint, int jnt, AffineTrans<double>* ue_trans, double m[4][4])
{
    double bs[4][4];
    bool ok = _get_affine_matrix(skin_joint->inverse_bind[jnt], m);
    ok = _get_affine_matrix(skin_joint->bind_shape, bs) && ok;
    _mul_matrix4(m, bs, m);
    if (ue_trans!=NULL) {
        double ue[4][4];
        ok = _get_affine_matrix(*ue_trans, ue) && ok;
        _mul_matrix4(m, ue, m);
    }
    return ok;
}


// joints_list (先頭のアンカーの次 top から) の中で，jl の親ジョイントの位置（順番）を返す．無い場合は -1
static int  _get_joint_parent_num(tList* top, tList* jl)
{
    int num = 0;
    for (tList* jp=top; jp!=NULL; jp=jp->next) {
        if (jp!=jl && jp->ldat.id==jl->ldat.lv) return num;
        num++;
    }
    return -1;
}


#define  JBXL_GLTF_TRS_EPS   1.0e-6
#define  JBXL_GLTF_SIMILAR_EPS 1.0e-2   // 相似変換とみなす相対誤差
#define  JBXL_GLTF_JOINT_EPS 1.0e-3     // SHELL 間でジョイントの行列が一致するとみなす誤差 (ジョイント空間)

// アフィン変換行列を translation (3), rotation (quaternion x, y, z, w), scale (3) に分解して trs[10] に格納する．
// 3x3 部分の列ベクトルが直交していない（せん断がある）場合は false を返す（trs には近似値が入る）．
static bool  _decompose_matrix4(const double m[4][4], double trs[10])
{
    double c[3][3];     // c[k] は k列目の列ベクトル
    double s[3];
    for (int k=0; k<3; k++) {
        trs[k] = m[k][3];
        s[k] = sqrt(m[0][k]*m[0][k] + m[1][k]*m[1][k] + m[2][k]*m[2][k]);
        if (s[k]<JBXL_EPS) s[k] = JBXL_EPS;
    }
    double det = m[0][0]*(m[1][1]*m[2][2]-m[1][2]*m[2][1]) - m[0][1]*(m[1][0]*m[2][2]-m[1][2]*m[2][0])
               + m[0][2]*(m[1][0]*m[2][1]-m[1][1]*m[2][0]);
    if (det<0.0) s[0] = -s[0];
    for (int k=0; k<3; k++) {
        for (int i=0; i<3; i++) c[k][i] = m[i][k]/s[k];
    }
    bool orthogonal = true;
    for (int a=0; a<3; a++) {
        for (int b=a+1; b<3; b++) {
            double dot = c[a][0]*c[b][0] + c[a][1]*c[b][1] + c[a][2]*c[b][2];
            if (fabs(dot)>1.0e-4) orthogonal = false;
        }
    }
    // 回転行列 r[i][j] = c[j][i] から Shepperd の方法で quaternion を求める
    double r11 = c[0][0], r12 = c[1][0], r13 = c[2][0];
    double r21 = c[0][1], r22 = c[1][1], r23 = c[2][1];
    double r31 = c[0][2], r32 = c[1][2], r33 = c[2][2];
    double qw, qx, qy, qz;
    double tr = r11 + r22 + r33;
    if (tr>=r11 && tr>=r22 && tr>=r33) {
        double t = 2.0*sqrt(Max(1.0 + tr, 0.0));
        qw = 0.25*t; qx = (r32-r23)/t; qy = (r13-r31)/t; qz = (r21-r12)/t;
    }
    else if (r11>=r22 && r11>=r33) {
        double t = 2.0*sqrt(Max(1.0 + r11 - r22 - r33, 0.0));
        qw = (r32-r23)/t; qx = 0.25*t; qy = (r12+r21)/t; qz = (r13+r31)/t;
    }
    else if (r22>=r33) {
        double t = 2.0*sqrt(Max(1.0 - r11 + r22 - r33, 0.0));
        qw = (r13-r31)/t; qx = (r12+r21)/t; qy = 0.25*t; qz = (r23+r32)/t;
    }
    else {
        double t = 2.0*sqrt(Max(1.0 - r11 - r22 + r33, 0.0));
        qw = (r21-r12)/t; qx = (r13+r31)/t; qy = (r23+r32)/t; qz = 0.25*t;
    }
    if (qw<0.0) { qw = -qw; qx = -qx; qy = -qy; qz = -qz;}
    double qn = sqrt(qw*qw + qx*qx + qy*qy + qz*qz);
    if (qn<JBXL_EPS) { qw = 1.0; qx = qy = qz = 0.0; qn = 1.0;}
    trs[3] = qx/qn; trs[4] = qy/qn; trs[5] = qz/qn; trs[6] = qw/qn;
    trs[7] = s[0];  trs[8] = s[1];  trs[9] = s[2];
    return orthogonal;
}


// 3x3 部分の最大の絶対値
static double  _max_abs_matrix3(const double m[4][4])
{
    double mx = 0.0;
    for (int i=0; i<3; i++) for (int j=0; j<3; j++) mx = Max(mx, fabs(m[i][j]));
    return mx;
}


// 3x3 部分が相似変換（直交行列 x 等方スケール）か．tol は相対誤差
static bool  _is_similarity_matrix3(const double m[4][4], double tol)
{
    double n[3];
    for (int k=0; k<3; k++) n[k] = sqrt(m[0][k]*m[0][k] + m[1][k]*m[1][k] + m[2][k]*m[2][k]);
    double mn = Min(n[0], Min(n[1], n[2]));
    double mx = Max(n[0], Max(n[1], n[2]));
    if (mn<JBXL_EPS || mx/mn-1.0>tol) return false;
    for (int a=0; a<3; a++) {
        for (int b=a+1; b<3; b++) {
            double dot = m[0][a]*m[0][b] + m[1][a]*m[1][b] + m[2][a]*m[2][b];
            if (fabs(dot)/(n[a]*n[b])>tol) return false;
        }
    }
    return true;
}


// 3x3 部分を極分解して直交行列部分を r に返す (r の並進は 0)．R(k+1) = (R(k) + R(k)^-T)/2 の反復
static bool  _polar_rotation_matrix3(const double m[4][4], double r[4][4])
{
    double a[4][4], inv[4][4];
    memset(a, 0, sizeof(a));
    for (int i=0; i<3; i++) for (int j=0; j<3; j++) a[i][j] = m[i][j];
    a[3][3] = 1.0;
    for (int it=0; it<100; it++) {
        if (!_inv_matrix4(a, inv)) return false;
        double diff = 0.0;
        for (int i=0; i<3; i++) {
            for (int j=0; j<3; j++) {
                double v = 0.5*(a[i][j] + inv[j][i]);
                diff = Max(diff, fabs(v - a[i][j]));
                a[i][j] = v;
            }
        }
        if (diff<1.0e-14) break;
    }
    memcpy(r, a, sizeof(a));
    return true;
}


/**
AffineTrans<double>  GLTFData::getAffineBaseTrans4Engine(void)

// ×使用するエンジンに合わせて.... (UNITY と UE で同じ? GLTFの規格のせい?)

FACET毎の Affine変換のパラメータを変更する．
*/
AffineTrans<double>  GLTFData::getAffineBaseTrans4Engine(void)
{
    AffineTrans<double> trans;
    for (int i=1; i<=4; i++) trans.element(i, i, 1.0);
    //
    trans.element(2, 2,  0.0);
    trans.element(3, 3,  0.0);
    trans.element(3, 2, -1.0);    // y -> -z
    trans.element(2, 3,  1.0);    // z -> y

    trans.computeComponents();

    return trans;
}


/**
 UV Map を処理する
*/
void  GLTFData::execAffineUVMap(MeshFacetNode* facet, AffineTrans<double>* affine)
{
    while (facet!=NULL) {
        // UV Map and PLANAR Texture
        /*
        size_t len = facet->num_texcrd*sizeof(UVMap<double>);
        UVMap<double>* uvmap = (UVMap<double>*)malloc(len);
        if (uvmap!=NULL) {
            memcpy(uvmap, facet->texcrd_value, len);
            //
            if (facet->material_param.mapping==MATERIAL_MAPPING_PLANAR) {
                Vector<double> scale(1.0, 1.0, 1.0);
                if (affine!=NULL) scale = affine->scale;
                facet->generatePlanarUVMap(scale, uvmap);
            }
            facet->execAffineTransUVMap(uvmap, facet->num_texcrd);
        }
        */

        if (facet->material_param.mapping==MATERIAL_MAPPING_PLANAR) {
           Vector<double> scale(1.0, 1.0, 1.0);
            if (affine!=NULL) scale = affine->getScale();
            facet->generatePlanarUVMap(scale, facet->texcrd_value);
        }
        facet->execAffineTransUVMap(facet->texcrd_value, facet->num_texcrd);

        facet = facet->next;
    }
    return;
}



//////////////////////////////////////////////////////////////////////////////////////////

/**
void  GLTFData::addShell(MeshObjectData* shelldata, bool collider, SkinJointData* skin_joint, tList* joints_connection)

この関数は SOLID毎に複数回呼ばれ，SOLIDに SHELLを追加する．

出力の前に checkSkinJoints() と checkShellSize() でジョイントとサイズを確認する．不整合がある場合や
作業領域を確保できない場合は，エラーを表示して data_error を立てる．以後の addShell() は何もせず，
outputFile() はファイルを出力しない．

@param  shelldata    SHELLデータ．複数の FACETを含む．
@param  collider     コライダーのサポート
@param  skin_joint   ジョイントデータ．デフォルトは NULL
@param  joints_connection  ジョイントの連結情報．デフォルトは NULL．skin_joint が NULL でなければ所有権はこのオブジェクトに移る
                           (SHELL を追加しない場合も，このオブジェクトの joints_list 以外は解放する)．skin_joint は解放しない．
                           既に所有している joints_list 自体を渡した場合は，そのまま使う (解放しない)．
*/
void  GLTFData::addShell(MeshObjectData* shelldata, bool collider, SkinJointData* skin_joint, tList* joints_connection)
{
    // SHELL を追加しない場合も，所有権を渡されたジョイントの連結情報は解放する（facet==NULL の場合と同じ）．
    if (shelldata==NULL) {
        if (skin_joint!=NULL && joints_connection!=NULL && joints_connection!=this->joints_list) del_tList(&joints_connection);
        return;
    }
    if (this->data_error) {
        PRINT_MESG("GLTFData::addShell: ERROR: an error has already occurred. the shell is skipped.\n");
        if (skin_joint!=NULL && joints_connection!=NULL && joints_connection!=this->joints_list) del_tList(&joints_connection);
        return;
    }
    // 形状（FACET）の無い SHELL は追加しない．ノードだけを追加すると，存在しないメッシュを参照する glTF になる（G-02）．
    // ジョイントの連結情報は，追加する場合はこのオブジェクトが所有するので，追加しない場合はここで解放する．
    if (shelldata->facet==NULL) {
        PRINT_MESG("GLTFData::addShell: WARNING: the shell has no facet (no geometry). the shell is skipped.\n");
        if (skin_joint!=NULL && joints_connection!=NULL && joints_connection!=this->joints_list) del_tList(&joints_connection);
        return;
    }

    if (this->shell_no==0 && this->gltf_name.buf==NULL) {
        if (shelldata->data_name.buf!=NULL) this->gltf_name = dup_Buffer(shelldata->data_name);
        else                                this->gltf_name = make_Buffer_bystr("Object");
    }
    if (shelldata->alt_name.buf!=NULL) {
        free_Buffer(&this->alt_name);
        this->alt_name = dup_Buffer(shelldata->alt_name);
    }

    this->has_joints = false;
    this->num_joints = 0;
    if (skin_joint!=NULL) {
        this->has_joints = true;
        this->num_joints = skin_joint->num_joints;
        if (joints_connection!=NULL) {
            if (this->joints_list==NULL) {
                this->joints_list = joints_connection;
            }
            // 既に所有しているリスト (this->joints_list) 自体が渡された場合は，解放も置換もしない (H-01a)．
            // 異なる新しいリストの場合だけ，前のリストを解放して置き換える．
            else if (joints_connection!=this->joints_list) {
                if (this->joints_list!=NULL) del_tList(&this->joints_list);
                this->joints_list = NULL;
                if (this->has_joints) {
                    this->joints_list = joints_connection;
                }
            }
        }
    }

    // 出力の前に，ジョイントの数と順序，データのサイズを確認する．
    int shell_indexes  = 0;
    int shell_vertexes = 0;
    if ((this->has_joints && !this->checkSkinJoints(skin_joint)) ||
        !this->checkShellSize(shelldata->facet, &shell_indexes, &shell_vertexes)) {
        this->data_error = true;
        free_Buffer(&this->alt_name);
        return;
    }
    MeshFacetNode* facet = NULL;

    // 重みの無い頂点に，近くの頂点の重みを設定する (glTF ではすべての頂点の重みの合計が 1 である必要がある)
    if (this->has_joints) {
        int ret = this->fillEmptyWeights(shelldata->facet);
        if (ret<0) {
            this->data_error = true;
            free_Buffer(&this->alt_name);
            return;
        }
        else if (ret>0) {
            // 重みを持つ頂点が無い SHELL は，スキンを付けずに（ジョイントの無い SHELL として）出力する
            PRINT_MESG("GLTFData::addShell: WARNING: no vertex in the shell has weights. the shell is output without skin.\n");
            this->has_joints = false;
            this->num_joints = 0;
            skin_joint = NULL;
        }
    }

    AffineTrans<double>* affine = shelldata->affineTrans;
    if (no_offset && affine!=NULL) {
        // 行列を直接設定した入力 (行列の方が新しい) では，成分から行列を作り直すと行列が失われるので，行列の平行移動だけを補正する．
        // それ以外は従来どおり成分の平行移動を補正して，成分から行列を作る．
        // エラー状態と有限でない行列はここでは補正しない（下の addRootNode() と addNodes() で data_error になる）．
        double m[4][4];
        if (affine->is_changed_matrix() && affine->_valid_matrix()) {
            if (affine->getLatestMatrix(m)) {
                if (this->shell_no==0) {
                    this->center.set(m[0][3], m[1][3], m[2][3]);
                }
                affine->setMatrix(1, 4, m[0][3] - this->center.x);
                affine->setMatrix(2, 4, m[1][3] - this->center.y);
                affine->setMatrix(3, 4, m[2][3] - this->center.z);
            }
        }
        else if (!affine->is_error()) {
            if (this->shell_no==0) {
                this->center = affine->getShift();
            }
            affine->setShift(affine->getShift() - this->center);
            affine->computeMatrix();
        }
    }
    facet = shelldata->facet;

    //
    this->addScenes();
    if (this->node_no==0) {
        this->addRootNode(affine);
        if (this->data_error) {         // Root の行列を float で出力できない
            free_Buffer(&this->alt_name);
            return;
        }
    }
    if (this->has_joints) {
        bool registered = false;
        try {
            registered = this->registerSkinJoints(skin_joint, affine);
        }
        catch (std::bad_alloc&) {       // スケルトンの作業用の複製や統合の確保の失敗．data_error なので出力しない
            PRINT_MESG("GLTFData::addShell: ERROR: no more memory for the skeleton.\n");
        }
        if (!registered) {
            this->data_error = true;
            free_Buffer(&this->alt_name);
            return;
        }
    }
    this->addNodes(affine);
    if (this->data_error) {             // ノードの行列を float で出力できない
        free_Buffer(&this->alt_name);
        return;
    }

    this->addTextures(facet);
    this->addMaterials(facet);

    this->addMeshes(facet);
    this->execAffineUVMap(facet, affine);
    // 頂点，法線，(変換後の) UV が float で出力できること (BIN データと accessor の min/max は float に変換する)
    if (!this->checkShellFloat(facet)) {
        this->data_error = true;
        free_Buffer(&this->alt_name);
        return;
    }

    // for bin data
    if (this->bin_mode==JBXL_GLTF_BIN_AOS) {
        this->addBufferViewsAoS(facet);
        this->addAccessorsAoS(facet);
    }
    else {
        this->addBufferViewsSoA(facet);
        this->addAccessorsSoA(facet);
    }

    if (this->has_joints) {
        this->addSkins();
        this->addBufferViewsIBM();
        this->addAccessorsIBM(); 
    }
    else {
        //del_json_node(&this->skins);  // --> closeSolid()
    }

    // for UE5 Bug
    AffineTrans<double> ue_trans;       // コンストラクタで単位変換になっている（init() を呼ぶと行列が残る）
    if (affine!=NULL && this->engine==JBXL_3D_ENGINE_UE) {
        AffineTrans<double> bstrans = this->getAffineBaseTrans4Engine();
        bool inv_ok1 = false, inv_ok2 = false;
        AffineTrans<double> invroot = this->affineRoot.getInverseAffine(&inv_ok1);
        // 積は行列のまま計算する．成分に分解できない (特異) 場合も行列は正確なので，逆行列の成否 (inv_ok2) で判定する．
        // 確保の失敗 (エラー状態)，有限でない値，射影の行列 (isAffineMatrix() が false) は出力しない
        bstrans.affineMatrixAfter(*affine);
        bstrans.affineMatrixBefore(invroot);
        bool aff_ok = bstrans.isAffineMatrix();
        ue_trans.free();                // コンストラクタの行列を解放してから，getInverseAffine() が作った行列を受け取る
        ue_trans = bstrans.getInverseAffine(&inv_ok2);  // 行列は正確な逆行列．computeMatrix() で成分から作り直すと，等方でないスケールと
                                                        // 軸に沿わない回転の場合に T*R*S で表せないので不正確になる（以前は呼んでいた）
        if (!inv_ok1 || !aff_ok || !inv_ok2) {      // 失敗時の単位変換で出力しない
            PRINT_MESG("GLTFData::addShell: ERROR: matrix for UE is not invertible or not finite, or no more memory.\n");
            this->data_error = true;
        }
        bstrans.free();
        invroot.free();
    }

    // BINデータ作成
    if (this->bin_seq) {
        // その都度 BINデータを作成していく
        if (this->bin_mode==JBXL_GLTF_BIN_AOS) {
            this->createBinDataSeqAoS(facet, shell_indexes, shell_vertexes);
        }
        else {
            this->createBinDataSeqSoA(facet, shell_indexes, shell_vertexes);
        }
        if (this->has_joints) this->createBinDataIBM(skin_joint, &ue_trans);
    }
    else {
        // データを一旦 GLTFShellNodeに保存．最後に closeSolid() で一気に BINデータを作成
        this->createShellGeometryData(facet, shell_indexes, shell_vertexes, skin_joint, &ue_trans);
    }
    ue_trans.free();

    //
    this->phantom_out = true;
    if (collider) {
        this->phantom_out = false;
    }
    //
    free_Buffer(&this->alt_name);
    this->shell_no++;
    return;
}


/*
bool  GLTFData::checkShellFloat(MeshFacetNode* facet)

SHELL の全ての FACET の頂点，法線，UV が float で出力できる (有限で，絶対値が FLT_MAX 以下) か．
BIN データ (createBinDataSeqAoS() 等) と accessor の min/max (getFacetMinMax()) は double を float に変換するので，
範囲外の値をキャストする前に検査する (範囲外の値のキャストは未定義動作)．UV は execAffineUVMap() の後の値を検査する．
false の場合は，エラーを表示する (呼出し側が data_error にする)．値は変更しない．
*/
bool  GLTFData::checkShellFloat(MeshFacetNode* facet)
{
    while (facet!=NULL) {
        for (int i=0; i<facet->num_vertex; i++) {
            bool ok = true;
            if (facet->vertex_value!=NULL) {
                ok = ok && _float_value(facet->vertex_value[i].x) && _float_value(facet->vertex_value[i].y) && _float_value(facet->vertex_value[i].z);
            }
            if (facet->normal_value!=NULL) {
                ok = ok && _float_value(facet->normal_value[i].x) && _float_value(facet->normal_value[i].y) && _float_value(facet->normal_value[i].z);
            }
            if (facet->texcrd_value!=NULL && i<facet->num_texcrd) {
                ok = ok && _float_value(facet->texcrd_value[i].u) && _float_value(facet->texcrd_value[i].v);
            }
            if (!ok) {
                PRINT_MESG("GLTFData::checkShellFloat: ERROR: vertex, normal or uv of the shell is not finite or out of float range.\n");
                return false;
            }
        }
        facet = facet->next;
    }
    return true;
}


/**
int  GLTFData::fillEmptyWeights(MeshFacetNode* facet)

SHELL の中で重みを持たない（重みの合計が 0 の）頂点に，最も近い（メッシュ座標で）重みを持つ頂点の重みをコピーする．

@retval  0  正常．すべての頂点が重みを持つ．
@retval  1  SHELL の中に重みを持つ頂点が無い．何もしない．
@retval -1  作業領域を確保できない．エラーを表示する．facet の weight_value は一部だけ書き換えられている．
*/
int  GLTFData::fillEmptyWeights(MeshFacetNode* facet)
{
    // 処理は MeshLib の共通関数 jbxl::FillEmptyWeights() に移した（DAE と共通）．API と挙動は従来と同じ．
    return jbxl::FillEmptyWeights(facet);
}


/**
bool  GLTFData::checkSkinJoints(SkinJointData* skin_joint)

スキンを出力する前に，ジョイントの情報が揃っているかを確認する．

- joints_list (先頭はアンカー) の要素数，skin_joint->num_joints (逆バインド行列の数) が一致すること．
  skins の joints, 逆バインド行列, JOINTS_0 の値はいずれも joints_list の順番で出力される．
- joints_list の各要素の id が 0〜num_joints-1 の範囲にあり，重複しないこと．
- joints_list の各要素の名前が skin_joint->joint_names[id] と一致すること (順序の確認)．
- JOINTS_0 は unsigned short で出力するので，num_joints が 65536 以下であること．
- SHELL 毎にジョイントの数や種類が違っても良い．スケルトンは registerSkinJoints() で名前によって統合される．

@retval true   問題なし．
@retval false  不一致がある．エラーを表示する．
*/
bool  GLTFData::checkSkinJoints(SkinJointData* skin_joint)
{
    if (skin_joint==NULL) {
        PRINT_MESG("GLTFData::checkSkinJoints: ERROR: skin joint data is NULL.\n");
        return false;
    }
    int num = skin_joint->num_joints;
    if (num<=0 || num>65536) {
        PRINT_MESG("GLTFData::checkSkinJoints: ERROR: invalid number of joints (%d).\n", num);
        return false;
    }
    if (skin_joint->inverse_bind==NULL || skin_joint->alt_inverse_bind==NULL) {
        PRINT_MESG("GLTFData::checkSkinJoints: ERROR: inverse bind matrices are NULL.\n");
        return false;
    }
    if (this->joints_list==NULL) {
        PRINT_MESG("GLTFData::checkSkinJoints: ERROR: joints list is NULL.\n");
        return false;
    }

    uByte* used = (uByte*)calloc((size_t)num, 1);
    if (used==NULL) {
        PRINT_MESG("GLTFData::checkSkinJoints: ERROR: no more memory.\n");
        return false;
    }
    bool ret = true;
    int  cnt = 0;
    tList* jl = this->joints_list->next;     // top is anchor
    while (jl!=NULL && ret) {
        int jnt = jl->ldat.id;
        if (jnt<0 || jnt>=num) {
            PRINT_MESG("GLTFData::checkSkinJoints: ERROR: joint number (%d) is out of range (0-%d).\n", jnt, num-1);
            ret = false;
        }
        else if (used[jnt]) {
            PRINT_MESG("GLTFData::checkSkinJoints: ERROR: joint number (%d) is duplicated.\n", jnt);
            ret = false;
        }
        else {
            used[jnt] = 1;
            const char* name = (jnt<skin_joint->joint_names.get_size()) ? skin_joint->joint_names.get_value(jnt) : NULL;
            const char* lnam = (const char*)jl->ldat.val.buf;
            if (name==NULL || lnam==NULL || lnam[0]=='\0' || strncmp(lnam+1, name, strlen(name))) {
                PRINT_MESG("GLTFData::checkSkinJoints: ERROR: joint is not in the correct order. %s != \"%s\"\n",
                                            lnam!=NULL ? lnam : "(null)", name!=NULL ? name : "(null)");
                ret = false;
            }
        }
        cnt++;
        jl = jl->next;
    }
    ::free(used);
    if (ret && cnt!=num) {
        PRINT_MESG("GLTFData::checkSkinJoints: ERROR: number of joints list (%d) is different from number of inverse bind matrices (%d).\n", cnt, num);
        ret = false;
    }
    return ret;
}


/**
bool  GLTFData::checkShellSize(MeshFacetNode* facet, int* shell_indexes, int* shell_vertexes)

SHELL中の indexデータと vertexデータの総数を数え，BINデータのサイズが溢れないかを確認する．
BINデータ全体 (bin_offset + この SHELLの分) は INT_MAX バイト以下とする (Buffer の大きさは int)．
has_joints と num_joints は設定済みであること．

@param  facet           SHELL中の FACETの先頭データ．
@param  shell_indexes   indexデータの総数を格納する変数へのポインタ．
@param  shell_vertexes  vertexデータの総数を格納する変数へのポインタ．

@retval true   問題なし．
@retval false  負の数，またはサイズが溢れる．エラーを表示する．
*/
bool  GLTFData::checkShellSize(MeshFacetNode* facet, int* shell_indexes, int* shell_vertexes)
{
    long long indexes  = 0;
    long long vertexes = 0;
    while (facet!=NULL) {
        if (facet->num_index<0 || facet->num_vertex<0) {
            PRINT_MESG("GLTFData::checkShellSize: ERROR: invalid number of index or vertex (%d, %d).\n", facet->num_index, facet->num_vertex);
            return false;
        }
        indexes  += facet->num_index;
        vertexes += facet->num_vertex;
        if (indexes>INT_MAX || vertexes>INT_MAX) {
            PRINT_MESG("GLTFData::checkShellSize: ERROR: too many indexes or vertexes.\n");
            return false;
        }
        facet = facet->next;
    }

    // I(uint x1), V(float x3), N(float x3), U(float x2) + J(ushort x4), W(float x4) + IBM(float x16 x num_joints)
    unsigned long long len = (unsigned long long)indexes*sizeof(unsigned int) + (unsigned long long)vertexes*sizeof(float)*8U;
    if (this->has_joints) {
        len += (unsigned long long)vertexes*(sizeof(short unsigned int)*4U + sizeof(float)*4U);
        len += (unsigned long long)this->num_joints*sizeof(float)*16U;
    }
    if ((unsigned long long)this->bin_offset + len > (unsigned long long)INT_MAX) {
        PRINT_MESG("GLTFData::checkShellSize: ERROR: binary data is too large (%u + %llu).\n", this->bin_offset, len);
        return false;
    }

    *shell_indexes  = (int)indexes;
    *shell_vertexes = (int)vertexes;
    return true;
}


void  GLTFData::addScenes(void)
{
    if (this->node_no==0) {
        json_set_str_val(this->scenes_name, (char*)this->gltf_name.buf);
        json_append_array_int_val(this->scenes_nodes, 0);
        this->node_offset = 1;
    }
    return;
}


void  GLTFData::addRootNode(AffineTrans<double>* affine)
{
    // Root node of model
    tJson* nodes_root = json_insert_parse(this->nodes, JBXL_GLTF_NODES_ROOT);
    this->nodes_children = json_append_array_key(nodes_root, "children");

    if (affine!=NULL) {
        // 入力の affine は変更しない．積は affine の最新の行列 (getLatestMatrix()) で計算する（以前は先頭で affine->computeMatrix() を
        // 呼んでいたので，行列を直接設定した入力 (setMatrix()) では，その行列が成分から作り直されて失われていた）．
        this->affineRoot.free();
        this->affineRoot = getAffineBaseTrans4Engine();
        // Root は積の平行移動だけを使う（線形部分は下で単位行列にする）．
        // 確保の失敗 (エラー状態)，有限でない値，射影の行列 (isAffineMatrix() が false) は出力しない (data_error)．
        // 成分に分解できない (特異) だけの場合は，computeMatrix() で古い成分から作り直さずに，積の行列の平行移動を使う．
        bool cmp_ok = this->affineRoot.affineMatrixAfter(*affine);
        if (!this->affineRoot.isAffineMatrix()) {
            PRINT_MESG("GLTFData::addRootNode: ERROR: root matrix is not finite or not affine, or no more memory.\n");
            this->data_error = true;
            this->node_no++;
            return;
        }
        if (cmp_ok) this->affineRoot.computeMatrix();      // 従来どおり (平行移動は積の行列と同じ)

        for (int j=1; j<=3; j++) {
            for (int i=1; i<=4; i++) {
                if (i==j) this->affineRoot.element(i, j, 1.0f);
                else      this->affineRoot.element(i, j, 0.0f);
            }
        }
        this->affineRoot.computeComponents();
        // float で出力できない値 (有限でない，又は FLT_MAX を超える) は出力しない．data_error にする
        for (int j=1; j<=4; j++) {
            for (int i=1; i<=4; i++) {
                double v = this->affineRoot.element(i, j);
                if (!std::isfinite(v) || fabs(v)>(double)FLT_MAX) {
                    if (!this->data_error) PRINT_MESG("GLTFData::addRootNode: ERROR: root matrix is not finite or out of float range.\n");
                    this->data_error = true;
                }
            }
        }
        if (this->data_error) {
            this->node_no++;
            return;
        }
        //
        tJson* root_matrix  = json_append_array_key(nodes_root, "matrix");
        for (int j=1; j<=4; j++) {
            for (int i=1; i<=4; i++) {
                json_append_array_real_val(root_matrix, (float)this->affineRoot.element(i, j));
            }
        }
    }
    
    this->node_no++;
    return;
}


void  GLTFData::addNodes(AffineTrans<double>* affine)
{
    char buf[LBUF];

    // nodes
    Buffer node_name = init_Buffer();
    if (this->alt_name.buf!=NULL) {
        node_name = dup_Buffer(this->alt_name);
    }
    else {
        node_name = make_Buffer_bystr("Node_#");
        cat_i2Buffer(this->node_no, &node_name);
    }

    memset(buf, 0, LBUF);
    snprintf(buf, LBUF-1, JBXL_GLTF_NODES_MESH, (char*)node_name.buf, this->shell_no);
    tJson* mesh = json_insert_parse(this->nodes, buf);
    free_Buffer(&node_name);

    if (this->has_joints) {
        // skins
        memset(buf, 0, LBUF);
        snprintf(buf, LBUF-1, JBXL_GLTF_NODES_SKIN, this->skin_no);
        json_insert_parse(mesh, buf);
    }
    //else {
    if (!this->has_joints || this->engine==JBXL_3D_ENGINE_UE) {     // for UE5 Bug
        // affine translarion
        tJson* matrix = json_append_array_key(mesh, "matrix");
        if (affine!=NULL) {
            AffineTrans<double> bstrans = this->getAffineBaseTrans4Engine();
            bool inv_ok = false;
            AffineTrans<double> invroot = this->affineRoot.getInverseAffine(&inv_ok);
            bool cmp_ok = bstrans.affineMatrixAfter(*affine);
            cmp_ok = bstrans.affineMatrixBefore(invroot) && cmp_ok;
            // 確保の失敗 (エラー状態)，有限でない値，射影の行列 (isAffineMatrix() が false) は出力しない (data_error)．
            // 成分に分解できた場合は，従来どおり成分 (T*R*S) から行列を作り直す（glTF のノード行列は TRS に分解できる必要がある．
            // せん断を含む場合は TRS の近似になる）．分解できない (特異) 場合は，古い成分で作り直さない．
            // 特異な積の行列は，TRS で表せる場合（スケール 0 の列があり，0 でない列が互いに直交する）はそのまま出力し，
            // 表せない場合（0 でない列が直交しない）は glTF の仕様 (Specification 3.5.3 Transformations) に反するので出力しない (data_error)．
            bool fok = inv_ok && bstrans.isAffineMatrix();
            if (fok && cmp_ok) bstrans.computeMatrix();

            // float で出力できない値 (有限でない，又は FLT_MAX を超える) はキャストしない．data_error にする
            // Root の逆変換が失敗した場合 (失敗時の単位変換) も出力しない
            for (int j=1; j<=4; j++) {
                for (int i=1; i<=4; i++) {
                    if (!_float_value(bstrans.element(i, j))) fok = false;
                }
            }
            bool trs_ok = true;
            if (fok && !cmp_ok) {
                double m[4][4];
                fok = bstrans.getLatestMatrix(m);
                trs_ok = _gltf_trs_matrix(m);
            }
            if (fok && !trs_ok) {
                PRINT_MESG("GLTFData::addNodes: ERROR: node matrix is singular and cannot be decomposed to TRS.\n");
                this->data_error = true;
            }
            else if (fok) {
                for (int j=1; j<=4; j++) {
                    for (int i=1; i<=4; i++) {
                        float element = (float)bstrans.element(i, j);
                        json_append_array_real_val(matrix, element);
                    }
                }
            }
            else {
                PRINT_MESG("GLTFData::addNodes: ERROR: node matrix is not finite, not affine or out of float range, or no more memory.\n");
                this->data_error = true;
            }
            bstrans.free();
            invroot.free();
        }
    }

    json_append_array_int_val(this->nodes_children, this->node_no);
    this->node_no++;

    return;
}


// SL のボーン (mPelvis, mFaceRoot など．名前が m で始まる) か．コリジョンボリューム (PELVIS など) は大文字で始まる
static bool  _is_sl_bone_name(const std::string& name)
{
    size_t pos = (!name.empty() && name[0]=='"') ? 1 : 0;
    return name.size()>pos+1 && name[pos]=='m' && isupper((unsigned char)name[pos+1]);
}


// SL のボーンの inverse_bind (joint.inv) の線形部分 (3x3) で，最も多くのボーンが共有するものを lmat に返す．
// SL のボーンは既定の姿勢で回転もスケールも持たないので，その inverse_bind の線形部分はバインド空間からジョイント空間への変換になる．
// コリジョンボリュームは独自の回転とスケールを持つので使わない．ボーンが無い場合は false．
static bool  _get_common_linear_matrix(std::vector<GLTFSkeletonJoint>& joints, double lmat[4][4])
{
    int num = (int)joints.size();
    int best = -1, best_cnt = 0;
    for (int a=0; a<num; a++) {
        if (!_is_sl_bone_name(joints[a].name)) continue;
        double tol = 1.0e-3*Max(_max_abs_matrix3(joints[a].inv), JBXL_EPS);
        int cnt = 0;
        for (int b=0; b<num; b++) {
            if (!_is_sl_bone_name(joints[b].name)) continue;
            bool same = true;
            for (int i=0; i<3 && same; i++) {
                for (int j=0; j<3; j++) {
                    if (fabs(joints[a].inv[i][j] - joints[b].inv[i][j])>tol) { same = false; break;}
                }
            }
            if (same) cnt++;
        }
        if (cnt>best_cnt) { best = a; best_cnt = cnt;}
    }
    if (best<0) return false;
    memset(lmat, 0, sizeof(double)*16);
    for (int i=0; i<3; i++) for (int j=0; j<3; j++) lmat[i][j] = joints[best].inv[i][j];
    lmat[3][3] = 1.0;
    return true;
}


// 正規の階層 tmpl の名前からインデックスへの対応を作る．名前の重複，親のインデックスの範囲外，循環がある場合は false
static bool  _joints_template_index(const GLTFJointsTemplate& tmpl, std::map<std::string, int>& index)
{
    index.clear();
    int num = (int)tmpl.names.size();
    if ((int)tmpl.parent.size()!=num) return false;
    for (int i=0; i<num; i++) {
        if (tmpl.parent[i]<-1 || tmpl.parent[i]>=num || tmpl.parent[i]==i) return false;
        if (!index.insert(std::make_pair(tmpl.names[i], i)).second) return false;
    }
    for (int i=0; i<num; i++) {
        int p = tmpl.parent[i], cnt = 0;
        while (p>=0 && cnt<=num) { p = tmpl.parent[p]; cnt++;}
        if (cnt>num) return false;
    }
    return true;
}


// スケルトンの全ての SHELL の階層 (vjoints, vparents) と矛盾しない一つの木 (parent) を作る (FBXDataTool の _fbx_merge_hierarchy() と同じ)．
// names はスケルトンのジョイントの名前．
// 正規の階層 tmpl がある場合: ジョイント j の親は，tmpl での j の祖先のうちスケルトンにある最も近いもの (無い場合は根)．
//   tmpl に無いジョイントがある場合は false．
// tmpl が無い場合: j の親は，j を含む各 SHELL での親の候補のうち，他の全ての候補を祖先に持つもの (最も深いもの)．祖先の関係は，
//   全ての SHELL の親子の関係を合わせて推移的に辿る．そのような候補が無い場合は false (関係が分からないものは推測しない)．
// どちらの場合も，循環する場合，統合した木を各 SHELL のジョイントに制限したときの最も近い祖先がその SHELL での親と一致しない
// 場合は false (矛盾)．
static bool  _merge_joint_hierarchy(const std::vector<std::string>& names, const std::vector<std::vector<int> >& vjoints,
                                    const std::vector<std::vector<int> >& vparents, const GLTFJointsTemplate* tmpl, std::vector<int>& parent)
{
    int njnt = (int)names.size();
    parent.assign(njnt, -1);
    if (vjoints.size()!=vparents.size()) return false;
    std::vector<std::vector<int> > vp(vjoints.size(), std::vector<int>(njnt, -2));     // SHELL v でのジョイント j の親．SHELL に無い場合は -2
    for (size_t v=0; v<vjoints.size(); v++) {
        if (vjoints[v].size()!=vparents[v].size()) return false;
        for (size_t k=0; k<vjoints[v].size(); k++) {
            int j = vjoints[v][k], p = vparents[v][k];
            if (j<0 || j>=njnt || p<-1 || p>=njnt || p==j || vp[v][j]!=-2) return false;
            vp[v][j] = p;
        }
        for (size_t k=0; k<vjoints[v].size(); k++) {
            int p = vparents[v][k];
            if (p>=0 && vp[v][p]==-2) return false;
        }
    }
    if (tmpl!=NULL) {
        std::map<std::string, int> index;
        if (!_joints_template_index(*tmpl, index)) return false;
        int ntmp = (int)tmpl->names.size();
        std::vector<int> t2s(ntmp, -1), s2t(njnt, -1);
        for (int j=0; j<njnt; j++) {
            std::map<std::string, int>::const_iterator it = index.find(names[j]);
            if (it==index.end() || t2s[it->second]>=0) return false;
            t2s[it->second] = j;
            s2t[j] = it->second;
        }
        for (int j=0; j<njnt; j++) {
            int p = tmpl->parent[s2t[j]], cnt = 0;
            while (p>=0 && t2s[p]<0 && cnt<=ntmp) { p = tmpl->parent[p]; cnt++;}
            parent[j] = (p>=0 && cnt<=ntmp) ? t2s[p] : -1;
        }
    }
    else {
        std::vector<std::vector<int> > up(njnt);        // 全ての SHELL の子 → 親の辺
        for (size_t v=0; v<vp.size(); v++) {
            for (int j=0; j<njnt; j++) {
                int p = vp[v][j];
                if (p>=0 && std::find(up[j].begin(), up[j].end(), p)==up[j].end()) up[j].push_back(p);
            }
        }
        for (int j=0; j<njnt; j++) {
            const std::vector<int>& cand = up[j];
            if (cand.empty()) continue;
            int best = -1;
            for (size_t c=0; c<cand.size() && best<0; c++) {
                bool deepest = true;
                for (size_t d=0; d<cand.size() && deepest; d++) {
                    if (d==c) continue;
                    // cand[d] が cand[c] の祖先か (辺を推移的に辿る)
                    bool anc = false;
                    std::vector<char> seen(njnt, 0);
                    std::vector<int>  stack(1, cand[c]);
                    seen[cand[c]] = 1;
                    while (!stack.empty() && !anc) {
                        int q = stack.back();
                        stack.pop_back();
                        for (size_t k=0; k<up[q].size(); k++) {
                            int r = up[q][k];
                            if (r==cand[d]) { anc = true; break;}
                            if (!seen[r]) { seen[r] = 1; stack.push_back(r);}
                        }
                    }
                    if (!anc) deepest = false;
                }
                if (deepest) best = cand[c];
            }
            if (best<0) return false;
            parent[j] = best;
        }
    }
    for (int j=0; j<njnt; j++) {
        int p = parent[j], cnt = 0;
        while (p>=0 && cnt<=njnt) { p = parent[p]; cnt++;}
        if (cnt>njnt) return false;
    }
    for (size_t v=0; v<vjoints.size(); v++) {
        for (size_t k=0; k<vjoints[v].size(); k++) {
            int p = parent[vjoints[v][k]];
            while (p>=0 && vp[v][p]==-2) p = parent[p];
            if (p!=vparents[v][k]) return false;
        }
    }
    return true;
}


// スケルトンのジョイントの名前
static std::vector<std::string>  _skeleton_joint_names(const std::vector<GLTFSkeletonJoint>& joints)
{
    std::vector<std::string> names(joints.size());
    for (size_t k=0; k<joints.size(); k++) names[k] = joints[k].name;
    return names;
}


/**
bool  GLTFData::setJointsHierarchy(tList* hierarchy)

以後の addShell() で使う正規のジョイントの階層（間引く前のジョイントのテンプレートの木）を設定する (FBXData::setJointsHierarchy() と同じ)．
hierarchy は joints_list と同じ形式のリスト（先頭はアンカー．ldat.id は ID，ldat.lv は親の ID，ldat.val は " が付いた名前）．
内容は複製する（所有権は移らない）．NULL の場合は，以後の SHELL の正規の階層を不明にする．

@retval false  ID や名前の重複，親子の循環がある．警告を表示して，以後の SHELL の正規の階層を不明にする．
              std::bad_alloc の場合は data_error にする．
*/
bool  GLTFData::setJointsHierarchy(tList* hierarchy)
{
    this->joints_template_no = -1;
    if (hierarchy==NULL) return true;

    try {
        GLTFJointsTemplate tmpl;
        std::map<int, int> ids;
        std::vector<int>   pid;
        for (tList* lp=hierarchy->next; lp!=NULL; lp=lp->next) {
            if (lp->ldat.val.buf==NULL || !ids.insert(std::make_pair(lp->ldat.id, (int)tmpl.names.size())).second) {
                PRINT_MESG("GLTFData::setJointsHierarchy: WARNING: joints hierarchy is invalid (duplicated id). it is not used.\n");
                return false;
            }
            tmpl.names.push_back((const char*)lp->ldat.val.buf);
            pid.push_back(lp->ldat.lv);
        }
        tmpl.parent.assign(tmpl.names.size(), -1);
        for (size_t i=0; i<pid.size(); i++) {
            std::map<int, int>::const_iterator it = ids.find(pid[i]);
            if (it!=ids.end()) tmpl.parent[i] = it->second;
        }
        std::map<std::string, int> index;
        if (tmpl.names.empty() || !_joints_template_index(tmpl, index)) {
            PRINT_MESG("GLTFData::setJointsHierarchy: WARNING: joints hierarchy is invalid (empty, duplicated name or cycle). it is not used.\n");
            return false;
        }
        for (size_t t=0; t<this->joints_templates.size(); t++) {
            if (this->joints_templates[t].names==tmpl.names && this->joints_templates[t].parent==tmpl.parent) {
                this->joints_template_no = (int)t;
                return true;
            }
        }
        this->joints_templates.push_back(tmpl);
        this->joints_template_no = (int)this->joints_templates.size() - 1;
    }
    catch (std::bad_alloc&) {
        this->data_error = true;
        PRINT_MESG("GLTFData::setJointsHierarchy: ERROR: no more memory.\n");
        return false;
    }
    return true;
}


// スケルトン a と b の内容を交換する（例外を投げない）
static void  _swap_skeleton(GLTFSkeleton& a, GLTFSkeleton& b)
{
    a.joints.swap(b.joints);
    a.view_joints.swap(b.view_joints);
    a.view_parents.swap(b.view_parents);
    double t[4][4];
    memcpy(t, a.armature, sizeof(t));     memcpy(a.armature, b.armature, sizeof(t));         memcpy(b.armature, t, sizeof(t));
    memcpy(t, a.inv_armature, sizeof(t)); memcpy(a.inv_armature, b.inv_armature, sizeof(t)); memcpy(b.inv_armature, t, sizeof(t));
    int n = a.tmpl; a.tmpl = b.tmpl; b.tmpl = n;
}


/**
bool  GLTFData::mergeSkeletons(int a, int b)

スケルトン b (a < b) を a に統合できる場合は統合する (後から登録した SHELL が，別々に作られたスケルトンの橋渡しになる場合．
FBXDataTool の _fbx_merge_skeletons() と同じ)．条件は SHELL の共有と同じ: 正規の階層が同じで，共通するジョイントがあり，
共通する全てのジョイントで Ga(j) = Y * Gb(j) となる定数行列 Y が存在し，階層を統合できること．名前が同じだけでは統合しない．
追加するジョイントの大域変換 Armature_a * Y * Gb(j) が float で出力できない (有限でない，又は FLT_MAX を超える) 場合や特異な場合も
統合しない (registerSkinJoints() の新規／共有の検査と同じ．既存のスケルトンは変更しない)．
内部の処理であり，registerSkinJoints() からだけ呼ぶ (private)．
b を使っていた skin (skin_joints と登録中の shell_skin) は a を使う．b の SHELL のバインドポーズは Armature_a * Y * Gb(j) * IBM になる
(b の SHELL を後から共有で登録した場合と同じ．IBM は SHELL のデータなので変わらない)．
全ての検査と確保を作業用のデータで行い，最後に例外を投げない処理だけで確定する．std::bad_alloc を投げる場合がある (何も変更しない)．
*/
bool  GLTFData::mergeSkeletons(int a, int b)
{
    if (a<0 || b<=a || b>=(int)this->skeletons.size()) return false;
    const GLTFSkeleton& sa = this->skeletons[a];
    const GLTFSkeleton& sb = this->skeletons[b];
    if (sa.tmpl!=sb.tmpl || sa.tmpl>=(int)this->joints_templates.size()) return false;
    const GLTFJointsTemplate* tmpl = (sa.tmpl>=0) ? &this->joints_templates[sa.tmpl] : NULL;

    int nb = (int)sb.joints.size();
    std::vector<int> bmap(nb, -1);
    int ref = -1;
    for (int k=0; k<nb; k++) {
        for (int m=0; m<(int)sa.joints.size(); m++) {
            if (sa.joints[m].name==sb.joints[k].name) { bmap[k] = m; break;}
        }
        if (ref<0 && bmap[k]>=0) ref = k;
    }
    if (ref<0) return false;

    double y[4][4], yinv[4][4];
    _mul_matrix4(sa.joints[bmap[ref]].mtx, sb.joints[ref].inv, y);    // Y = Ga(r) * Gb(r)^-1
    if (!_inv_matrix4(y, yinv)) return false;
    for (int k=0; k<nb; k++) {
        if (bmap[k]<0) continue;
        double e[4][4];
        _mul_matrix4(y, sb.joints[k].mtx, e);
        _mul_matrix4(sa.joints[bmap[k]].inv, e, e);
        for (int i=0; i<3; i++) {
            for (int m=0; m<4; m++) {
                if (!(fabs(e[i][m] - ((i==m) ? 1.0 : 0.0))<=JBXL_GLTF_JOINT_EPS)) return false;
            }
        }
    }
    bool yid = true;
    for (int i=0; i<4; i++) for (int m=0; m<4; m++) if (y[i][m]!=((i==m) ? 1.0 : 0.0)) yid = false;

    GLTFSkeleton cand = sa;
    size_t first_new = cand.joints.size();
    for (int k=0; k<nb; k++) {
        if (bmap[k]>=0) continue;
        GLTFSkeletonJoint joint = sb.joints[k];
        if (!yid) {
            _mul_matrix4(y, sb.joints[k].mtx, joint.mtx);
            if (!_inv_matrix4(joint.mtx, joint.inv)) return false;
        }
        cand.joints.push_back(joint);
        bmap[k] = (int)cand.joints.size() - 1;
    }
    for (size_t v=0; v<sb.view_joints.size() && v<sb.view_parents.size(); v++) {
        std::vector<int> vj, vpar;
        for (size_t k=0; k<sb.view_joints[v].size() && k<sb.view_parents[v].size(); k++) {
            int j = sb.view_joints[v][k], p = sb.view_parents[v][k];
            if (j<0 || j>=nb || p<-1 || p>=nb) return false;
            vj.push_back(bmap[j]);
            vpar.push_back(p>=0 ? bmap[p] : -1);
        }
        cand.view_joints.push_back(vj);
        cand.view_parents.push_back(vpar);
    }
    std::vector<int> merged;
    if (!_merge_joint_hierarchy(_skeleton_joint_names(cand.joints), cand.view_joints, cand.view_parents, tmpl, merged)) return false;
    for (size_t k=0; k<cand.joints.size(); k++) cand.joints[k].parent = (merged[k]>=0) ? cand.joints[merged[k]].name : std::string();
    // 追加するジョイントの大域変換 Armature_a * G(j) が float で出力でき，正則であること (registerSkinJoints() の新規／共有と同じ条件)．
    // 満たさない場合は統合しない (a，b は別のスケルトンのまま)
    for (size_t k=first_new; k<cand.joints.size(); k++) {
        double g[4][4], ginv[4][4];
        _mul_matrix4(cand.armature, cand.joints[k].mtx, g);
        if (!_float_matrix4(g) || !_inv_matrix4(g, ginv)) return false;
    }

    // b を使う skin のジョイントのインデックス
    std::vector<std::vector<int> > sj(this->skin_joints.size());
    for (size_t s=0; s<this->skin_joints.size(); s++) {
        if (this->skin_joints[s].skeleton!=b) continue;
        sj[s] = this->skin_joints[s].joints;
        for (size_t c=0; c<sj[s].size(); c++) {
            if (sj[s][c]<0 || sj[s][c]>=nb) return false;
            sj[s][c] = bmap[sj[s][c]];
        }
    }
    std::vector<int> cur;
    if (this->shell_skin.skeleton==b) {
        cur = this->shell_skin.joints;
        for (size_t c=0; c<cur.size(); c++) {
            if (cur[c]<0 || cur[c]>=nb) return false;
            cur[c] = bmap[cur[c]];
        }
    }

    // 確定（例外を投げない処理だけ）
    this->skeletons[a].joints.swap(cand.joints);
    this->skeletons[a].view_joints.swap(cand.view_joints);
    this->skeletons[a].view_parents.swap(cand.view_parents);
    for (size_t s=0; s<this->skin_joints.size(); s++) {
        if (this->skin_joints[s].skeleton==b) {
            this->skin_joints[s].skeleton = a;
            this->skin_joints[s].joints.swap(sj[s]);
        }
        else if (this->skin_joints[s].skeleton>b) this->skin_joints[s].skeleton--;
    }
    if (this->shell_skin.skeleton==b) {
        this->shell_skin.skeleton = a;
        this->shell_skin.joints.swap(cur);
    }
    else if (this->shell_skin.skeleton>b) this->shell_skin.skeleton--;
    for (int k=b; k+1<(int)this->skeletons.size(); k++) _swap_skeleton(this->skeletons[k], this->skeletons[k+1]);
    this->skeletons.pop_back();
    return true;
}


bool  GLTFData::registerSkinJoints(SkinJointData* skin_joint, AffineTrans<double>* affine)
{
    // SHELL のジョイントをスケルトンに登録する．
    //
    // ジョイント j のバインド時の行列（SHELL のバインド空間）を B(j) = inverse_bind[j]^-1 とする．
    // 新しいスケルトンでは Armature = trans * bind_shape^-1 (trans は SHELL の変換，Root 空間) とし，ジョイントの行列を B(j) とする．
    // Armature * B(j) * IBM(j) = Armature * B(j) * inverse_bind[j] * bind_shape = trans となり，バインドポーズで静的なメッシュと一致する．
    //
    // 同じ骨格にリグされた SHELL でも，バインド空間の単位や軸の向きが違う場合がある (cm と m，Y-up と Z-up など)．
    // その場合 inverse_bind は右から定数行列 M を掛けた関係 (inverse_bind_k = inverse_bind_g * M) になるので，
    // スケルトンの行列 G(j) と G(j) = X * B_k(j) となる定数行列 X (= M) が，共通するすべてのジョイントで存在すれば，
    // そのスケルトンを使う（無いジョイントは X * B_k(j) として追加する）．この SHELL はバインドポーズで Armature * X * bind_shape の
    // 位置になる（スケルトンを共有する他の SHELL との位置関係が保たれる．装着した状態の配置）．
    // 共通するジョイントが無いスケルトンは，X を決められない（バインド空間の関係を確認できない）ので使わない．
    // 行列が整合しても，階層が矛盾する (_merge_joint_hierarchy()) スケルトンは使わない．
    // そのようなスケルトンが無ければ，新しいスケルトンを作る．
    // bind_shape は，新しいスケルトンと共有の両方で，有限で正則であることを最初に検査する．
    //
    // inverse_bind はせん断を含む場合があるので，AffineTrans の成分を経由せずに行列のまま計算する．
    // alt_inverse_bind（ジョイント位置）は親からの相対位置で，テンプレートで間引かれたジョイントの分が含まれないので使用しない．
    this->shell_skin.skin     = NULL;
    this->shell_skin.skeleton = -1;
    this->shell_skin.joints.clear();
    if (skin_joint==NULL || this->joints_list==NULL) return false;

    // SHELL のジョイント（joints_list の順番）
    tList* jt = this->joints_list->next;    // top is anchor
    std::vector<GLTFSkeletonJoint> shell_joints;
    for (tList* jl=jt; jl!=NULL; jl=jl->next) {
        GLTFSkeletonJoint joint;
        joint.name = (const char*)jl->ldat.val.buf;
        int pnum = _get_joint_parent_num(jt, jl);
        if (pnum>=0) {
            tList* pp = jt;
            for (int k=0; k<pnum; k++) pp = pp->next;
            joint.parent = (const char*)pp->ldat.val.buf;
        }
        joint.node = -1;
        if (!_get_affine_matrix(skin_joint->inverse_bind[jl->ldat.id], joint.inv) || !_inv_matrix4(joint.inv, joint.mtx)) {
            PRINT_MESG("GLTFData::registerSkinJoints: ERROR: inverse bind matrix of joint %s is not finite or singular, or no more memory.\n", joint.name.c_str());
            return false;
        }
        shell_joints.push_back(joint);
    }
    int nshell = (int)shell_joints.size();

    double bind_shape[4][4], inv_bind_shape[4][4];
    if (!_get_affine_matrix(skin_joint->bind_shape, bind_shape) || !_inv_matrix4(bind_shape, inv_bind_shape)) {    // 有限でない場合も false
        PRINT_MESG("GLTFData::registerSkinJoints: ERROR: bind shape matrix is not finite or singular, or no more memory.\n");
        return false;
    }
    // SHELL での親 (SHELL 内のインデックス)
    std::vector<int> sparent(nshell, -1);
    for (int j=0; j<nshell; j++) {
        if (shell_joints[j].parent.empty()) continue;
        for (int k=0; k<nshell; k++) if (k!=j && shell_joints[k].name==shell_joints[j].parent) { sparent[j] = k; break;}
    }
    // 正規の階層 (setJointsHierarchy()) が分かる場合は，SHELL の階層がその部分集合として妥当か調べる
    int tmpl_no = -1;
    if (this->joints_template_no>=0 && this->joints_template_no<(int)this->joints_templates.size()) {
        std::vector<std::vector<int> > vj(1, std::vector<int>(nshell)), vpar(1, sparent);
        for (int j=0; j<nshell; j++) vj[0][j] = j;
        std::vector<int> merged;
        if (_merge_joint_hierarchy(_skeleton_joint_names(shell_joints), vj, vpar, &this->joints_templates[this->joints_template_no], merged)) {
            tmpl_no = this->joints_template_no;
        }
        else {
            PRINT_MESG("GLTFData::registerSkinJoints: WARNING: joint hierarchy of the shell does not match the joints template. the template is not used for the shell.\n");
        }
    }
    const GLTFJointsTemplate* tmpl = (tmpl_no>=0) ? &this->joints_templates[tmpl_no] : NULL;

    // 共通するジョイントで G(j) = X * B_k(j) となり，階層が矛盾しないスケルトンを探す
    int    skl = -1;
    bool   conflict = false;
    GLTFSkeleton work;          // 共有する場合の，統合したジョイントと階層（作業用の複製．最後に確定する）
    std::vector<int> jidx;      // SHELL のジョイントの，スケルトン内のインデックス
    for (int s=0; s<(int)this->skeletons.size() && skl<0; s++) {
        GLTFSkeleton& skeleton = this->skeletons[s];
        if (skeleton.tmpl!=tmpl_no) continue;      // 正規の階層が違う (不明と既知も区別する)
        std::vector<int> shared(nshell, -1);
        int ref = -1;
        for (int j=0; j<nshell; j++) {
            for (int k=0; k<(int)skeleton.joints.size(); k++) {
                if (skeleton.joints[k].name==shell_joints[j].name) { shared[j] = k; break;}
            }
            if (ref<0 && shared[j]>=0) ref = j;
        }
        if (ref<0) continue;        // 共通するジョイントが無い
        double x[4][4], xinv[4][4];
        _mul_matrix4(skeleton.joints[shared[ref]].mtx, shell_joints[ref].inv, x);    // X = G(r) * inverse_bind_k(r)
        if (!_inv_matrix4(x, xinv)) continue;       // 有限でない，又は特異

        // G(j)^-1 * X * B_k(j) が単位行列か（並進はジョイント空間での誤差）
        bool match = true;
        for (int j=0; j<nshell && match; j++) {
            if (shared[j]<0) continue;
            double e[4][4];
            _mul_matrix4(x, shell_joints[j].mtx, e);
            _mul_matrix4(skeleton.joints[shared[j]].inv, e, e);
            for (int i=0; i<3 && match; i++) {
                for (int m=0; m<4; m++) {
                    if (!(fabs(e[i][m] - ((i==m) ? 1.0 : 0.0))<=JBXL_GLTF_JOINT_EPS)) { match = false; break;}   // NaN は不一致
                }
            }
        }
        if (!match) continue;

        bool xid = true;
        for (int i=0; i<4; i++) for (int m=0; m<4; m++) if (x[i][m]!=((i==m) ? 1.0 : 0.0)) xid = false;
        // 作業用の複製にジョイントと階層を追加して，階層を統合できるか調べる
        GLTFSkeleton cand = skeleton;
        std::vector<int> cidx(nshell, -1);
        for (int j=0; j<nshell; j++) {
            if (shared[j]>=0) { cidx[j] = shared[j]; continue;}
            GLTFSkeletonJoint joint = shell_joints[j];
            if (!xid) {
                _mul_matrix4(x, shell_joints[j].mtx, joint.mtx);     // G(j) = X * B_k(j)
                if (!_inv_matrix4(joint.mtx, joint.inv)) {
                    PRINT_MESG("GLTFData::registerSkinJoints: ERROR: matrix of joint %s is not finite or singular.\n", joint.name.c_str());
                    return false;
                }
            }
            cand.joints.push_back(joint);
            cidx[j] = (int)cand.joints.size() - 1;
        }
        std::vector<int> vpar(nshell, -1);
        for (int j=0; j<nshell; j++) if (sparent[j]>=0) vpar[j] = cidx[sparent[j]];
        cand.view_joints.push_back(cidx);
        cand.view_parents.push_back(vpar);
        std::vector<int> merged;
        if (!_merge_joint_hierarchy(_skeleton_joint_names(cand.joints), cand.view_joints, cand.view_parents, tmpl, merged)) {
            conflict = true;
            continue;
        }
        for (size_t k=0; k<cand.joints.size(); k++) cand.joints[k].parent = (merged[k]>=0) ? cand.joints[merged[k]].name : std::string();
        skl = s;
        work.joints.swap(cand.joints);
        work.view_joints.swap(cand.view_joints);
        work.view_parents.swap(cand.view_parents);
        jidx.swap(cidx);
    }
    if (conflict && skl<0) {
        PRINT_MESG("GLTFData::registerSkinJoints: joint hierarchy of the shell conflicts with other shells. another skeleton is used.\n");
    }

    if (skl<0) {
        GLTFSkeleton skeleton;
        skeleton.tmpl = tmpl_no;
        // trans は addNodes() のメッシュの変換と同じ
        AffineTrans<double> trans   = this->getAffineBaseTrans4Engine();
        bool inv_ok = false;
        AffineTrans<double> invroot = this->affineRoot.getInverseAffine(&inv_ok);
        if (!inv_ok) {                  // 失敗時の単位変換で出力しない
            PRINT_MESG("GLTFData::registerSkinJoints: ERROR: root matrix is not invertible or not finite.\n");
            this->data_error = true;
        }
        if (affine!=NULL) trans.affineMatrixAfter(*affine);
        trans.affineMatrixBefore(invroot);
        // 積は行列のまま使う（成分に分解できない場合も行列は正確．特異なら下の _inv_matrix4() で失敗する）．
        // 確保の失敗 (エラー状態)，有限でない値，射影の行列は出力しない
        if (!trans.isAffineMatrix()) {
            PRINT_MESG("GLTFData::registerSkinJoints: ERROR: armature matrix is not finite or not affine, or no more memory.\n");
            trans.free();
            invroot.free();
            return false;
        }
        _get_affine_matrix(trans, skeleton.armature);
        _mul_matrix4(skeleton.armature, inv_bind_shape, skeleton.armature);
        trans.free();
        invroot.free();

        // rez された状態で prim が bind_shape と違う比率に変形されている（パーツを箱に詰めた服やボディなど）と，
        // 静的な変換をそのまま使うとスケルトンとメッシュが歪む．
        // SL のボーンの多くが共有する inverse_bind の線形部分 L（バインド空間 -> ジョイント空間）に対して，
        // Armature * L^-1 が相似変換でなければ，Armature の線形部分を「静的な変換の回転 * L」（ジョイント空間で等倍，SL の avatar の
        // スケール）に置き換える．位置はメッシュの中心 (bind_shape の並進) が静的な位置と一致するようにする．
        double lmat[4][4];
        if (_get_common_linear_matrix(shell_joints, lmat)) {
            double linv[4][4], q[4][4];
            if (_inv_matrix4(lmat, linv)) {
                _mul_matrix4(skeleton.armature, linv, q);
                double rot[4][4];
                if (!_is_similarity_matrix3(q, JBXL_GLTF_SIMILAR_EPS) && _polar_rotation_matrix3(q, rot)) {
                    double center[3], before[3], after[3];
                    for (int i=0; i<3; i++) center[i] = bind_shape[i][3];
                    for (int i=0; i<3; i++) before[i] = skeleton.armature[i][0]*center[0] + skeleton.armature[i][1]*center[1] + skeleton.armature[i][2]*center[2] + skeleton.armature[i][3];
                    double arm[4][4];
                    _mul_matrix4(rot, lmat, arm);
                    for (int i=0; i<3; i++) {
                        after[i] = arm[i][0]*center[0] + arm[i][1]*center[1] + arm[i][2]*center[2];
                        arm[i][3] = before[i] - after[i];
                    }
                    arm[3][0] = arm[3][1] = arm[3][2] = 0.0;
                    arm[3][3] = 1.0;
                    memcpy(skeleton.armature, arm, sizeof(arm));
                    PRINT_MESG("GLTFData::registerSkinJoints: shape of the rezzed shell is distorted from the bind shape. the skeleton is placed in avatar scale.\n");
                }
            }
        }
        if (!_float_matrix4(skeleton.armature) || !_inv_matrix4(skeleton.armature, skeleton.inv_armature)) {
            PRINT_MESG("GLTFData::registerSkinJoints: ERROR: armature matrix is not finite or singular.\n");
            return false;
        }
        // ジョイントと階層 (SHELL の親．階層が循環する等で統合できない場合は，従来どおり入力の親のまま addSkeletonNodes() に任せる)
        for (int j=0; j<nshell; j++) {
            skeleton.joints.push_back(shell_joints[j]);
            jidx.push_back(j);
        }
        skeleton.view_joints.push_back(jidx);
        skeleton.view_parents.push_back(sparent);
        std::vector<int> merged;
        if (_merge_joint_hierarchy(_skeleton_joint_names(skeleton.joints), skeleton.view_joints, skeleton.view_parents, tmpl, merged)) {
            for (int k=0; k<nshell; k++) skeleton.joints[k].parent = (merged[k]>=0) ? skeleton.joints[merged[k]].name : std::string();
        }
        else {
            PRINT_MESG("GLTFData::registerSkinJoints: WARNING: joint hierarchy of the shell is invalid.\n");
        }
        // ジョイントの大域変換 Armature * G(j) が有限で正則であること (出力は float)
        for (int j=0; j<nshell; j++) {
            double g[4][4], ginv[4][4];
            _mul_matrix4(skeleton.armature, skeleton.joints[j].mtx, g);
            if (!_float_matrix4(g) || !_inv_matrix4(g, ginv)) {
                PRINT_MESG("GLTFData::registerSkinJoints: ERROR: matrix of joint %s is not finite or singular.\n", shell_joints[j].name.c_str());
                return false;
            }
        }
        if (!this->skeletons.empty()) {
            PRINT_MESG("GLTFData::registerSkinJoints: joints of the shell do not match other shells. another skeleton is used.\n");
        }
        this->skeletons.push_back(skeleton);
        skl = (int)this->skeletons.size() - 1;
    }
    else {
        // 追加したジョイントの大域変換 Armature * G(j) が有限で正則であること (出力は float)
        for (int j=0; j<nshell; j++) {
            double g[4][4], ginv[4][4];
            _mul_matrix4(this->skeletons[skl].armature, work.joints[jidx[j]].mtx, g);
            if (!_float_matrix4(g) || !_inv_matrix4(g, ginv)) {
                PRINT_MESG("GLTFData::registerSkinJoints: ERROR: matrix of joint %s is not finite or singular.\n", shell_joints[j].name.c_str());
                return false;
            }
        }
        // 確定
        this->skeletons[skl].joints.swap(work.joints);
        this->skeletons[skl].view_joints.swap(work.view_joints);
        this->skeletons[skl].view_parents.swap(work.view_parents);
    }
    this->shell_skin.joints = jidx;
    this->shell_skin.skeleton = skl;

    // 後から登録した SHELL が，別々に作られたスケルトンの橋渡しになる場合は統合する
    int bridged = 0;
    bool again = true;
    while (again) {
        again = false;
        for (int a=0; a<(int)this->skeletons.size() && !again; a++) {
            for (int b=a+1; b<(int)this->skeletons.size() && !again; b++) {
                if (this->mergeSkeletons(a, b)) { bridged++; again = true;}
            }
        }
    }
    if (bridged>0) PRINT_MESG("GLTFData::registerSkinJoints: skeletons are merged through the joints of the shell.\n");

    return true;
}


void  GLTFData::addSkeletonNodes(void)
{
    // スケルトン毎に Armature とジョイントのノードを出力し，skins に skeleton と joints を追加する．
    // ジョイントのローカル行列 = mtx(親)^-1 * mtx(j)．親が無い場合は mtx(j)．これを translation, rotation, scale に分解して出力する．
    // コリジョンボリューム (PELVIS, BELLY など) は回転とスケールを持つ．
    // テンプレートで親が選ばれていない（または親がスケルトンに無い）ジョイントは Armature の子にする．
    char buf[LBUF];

    for (int s=0; s<(int)this->skeletons.size(); s++) {
        GLTFSkeleton& skeleton = this->skeletons[s];
        int njnt = (int)skeleton.joints.size();

        // 親のインデックス
        std::vector<int> parent(njnt, -1);
        for (int j=0; j<njnt; j++) {
            if (skeleton.joints[j].parent.empty()) continue;
            for (int k=0; k<njnt; k++) {
                if (k!=j && skeleton.joints[k].name==skeleton.joints[j].parent) { parent[j] = k; break;}
            }
        }
        // 親を辿って循環していないか確認する（テンプレートの木構造から作るので通常は起きない）
        for (int j=0; j<njnt; j++) {
            int p = parent[j];
            int cnt = 0;
            while (p>=0 && cnt<=njnt) { p = parent[p]; cnt++;}
            if (cnt>njnt) parent[j] = -1;
        }

        // Armature
        int armature_node = (int)this->node_no;
        for (int j=0; j<njnt; j++) skeleton.joints[j].node = armature_node + 1 + j;

        memset(buf, 0, LBUF);
        if (s==0) snprintf(buf, LBUF-1, JBXL_GLTF_NODES_ARMATURE);
        else      snprintf(buf, LBUF-1, JBXL_GLTF_NODES_ARMATURE_N, s+1);
        tJson* skeleton_root = json_insert_parse(this->nodes, buf);
        tJson* skeleton_children = json_append_array_key(skeleton_root, "children");
        for (int j=0; j<njnt; j++) {
            if (parent[j]<0) json_append_array_int_val(skeleton_children, skeleton.joints[j].node);
        }
        tJson* skeleton_matrix = json_append_array_key(skeleton_root, "matrix");
        if (!_float_matrix4(skeleton.armature)) {           // registerSkinJoints() で検査済み
            PRINT_MESG("GLTFData::addSkeletonNodes: ERROR: armature matrix is not finite.\n");
            this->data_error = true;
            return;
        }
        for (int j=0; j<4; j++) {
            for (int i=0; i<4; i++) {
                json_append_array_real_val(skeleton_matrix, (float)skeleton.armature[i][j]);
            }
        }
        json_append_array_int_val(this->nodes_children, armature_node);
        this->node_no++;

        // Joints
        for (int j=0; j<njnt; j++) {
            GLTFSkeletonJoint& joint = skeleton.joints[j];
            memset(buf, 0, LBUF);
            snprintf(buf, LBUF-1, JBXL_GLTF_NODES_SKLTN, joint.name.c_str());
            tJson* skltn = json_insert_parse(this->nodes, buf);

            int count = 0;
            tJson* children = json_append_array_key(skltn, "children");
            for (int k=0; k<njnt; k++) {
                if (parent[k]==j) {
                    json_append_array_int_val(children, skeleton.joints[k].node);
                    count++;
                }
            }
            if (count==0) del_json_node(&children);

            double local[4][4];
            if (parent[j]>=0) _mul_matrix4(skeleton.joints[parent[j]].inv, joint.mtx, local);
            else              memcpy(local, joint.mtx, sizeof(local));

            double trs[10];
            bool trs_ok = _finite_matrix4(local);
            if (trs_ok && !_decompose_matrix4(local, trs)) {
                PRINT_MESG("GLTFData::addSkeletonNodes: WARNING: local matrix of joint %s has shear. it is approximated.\n", joint.name.c_str());
            }
            for (int i=0; i<10 && trs_ok; i++) if (!std::isfinite(trs[i]) || fabs(trs[i])>(double)FLT_MAX) trs_ok = false;
            if (!trs_ok) {      // float で出力できない値は出力しない
                PRINT_MESG("GLTFData::addSkeletonNodes: ERROR: local transform of joint %s is not finite.\n", joint.name.c_str());
                this->data_error = true;
                return;
            }
            tJson* shift = json_append_array_key(skltn, "translation");
            for (int i=0; i<3; i++) json_append_array_real_val(shift, (float)trs[i]);
            if (fabs(trs[3])>JBXL_GLTF_TRS_EPS || fabs(trs[4])>JBXL_GLTF_TRS_EPS || fabs(trs[5])>JBXL_GLTF_TRS_EPS) {
                tJson* rotation = json_append_array_key(skltn, "rotation");
                for (int i=3; i<7; i++) json_append_array_real_val(rotation, (float)trs[i]);
            }
            if (fabs(trs[7]-1.0)>JBXL_GLTF_TRS_EPS || fabs(trs[8]-1.0)>JBXL_GLTF_TRS_EPS || fabs(trs[9]-1.0)>JBXL_GLTF_TRS_EPS) {
                tJson* scale = json_append_array_key(skltn, "scale");
                for (int i=7; i<10; i++) json_append_array_real_val(scale, (float)trs[i]);
            }
            this->node_no++;
        }
    }

    // skins
    for (int k=0; k<(int)this->skin_joints.size(); k++) {
        GLTFSkinJoints& sj = this->skin_joints[k];
        if (sj.skin==NULL || sj.skeleton<0 || sj.skeleton>=(int)this->skeletons.size()) continue;
        GLTFSkeleton& skeleton = this->skeletons[sj.skeleton];
        int armature_node = skeleton.joints.empty() ? 0 : skeleton.joints[0].node - 1;
        json_append_obj_int_val(sj.skin, "skeleton", armature_node);
        tJson* jnt = json_append_array_key(sj.skin, "joints");
        for (int j=0; j<(int)sj.joints.size(); j++) {
            json_append_array_int_val(jnt, skeleton.joints[sj.joints[j]].node);
        }
    }
    return;
}


void  GLTFData::addTextures(MeshFacetNode* facet)
{
    if (facet==NULL) return;
    char buf[LBUF];

    while (facet!=NULL) {
        char* image_name = (char*)facet->material_param.texture.getName();
        if (!facet->same_material && image_name!=NULL) {    // テクスチャ名が無い場合は画像を登録しない
            tList* lt = search_key_tList(this->image_list, image_name, 1);
            //
            if (lt==NULL) {
                Buffer file_name = make_Buffer_str(image_name);
                canonical_filename_Buffer(&file_name, TRUE);
                tList* ltend = find_tList_end(this->image_list);
                add_tList_node_bystr(ltend, this->image_no, 0, (char*)file_name.buf, NULL, NULL, 0);
                // images
                memset(buf, 0, LBUF);
                snprintf(buf, LBUF-1, JBXL_GLTF_IMAGES, (char*)file_name.buf);
                json_insert_parse(this->images, buf);

                // textures
                memset(buf, 0, LBUF);
                snprintf(buf, LBUF-1, JBXL_GLTF_TEXTURES, this->image_no);
                json_insert_parse(this->textures, buf);

                free_Buffer(&file_name);
                this->image_no++;
            }
        }
        facet = facet->next;
    }
    return;
}


void  GLTFData::addMaterials(MeshFacetNode* facet)
{
    if (facet==NULL) return;
    char buf[LBUF];

    while (facet!=NULL) {
        // material_id はテクスチャ名が無い場合に空になる．その場合はマテリアルを登録しない
        if (!facet->same_material && facet->material_id.buf!=NULL) {
            char* material_name = (char*)facet->material_id.buf; 
            if (material_name[0]=='#') material_name++;
            //
            tList* lt = search_key_tList(this->material_list, material_name, 1);
            if (lt==NULL) {
                tList* ltend = find_tList_end(this->material_list);
                add_tList_node_bystr(ltend, this->material_no, 0, material_name, NULL, NULL, 0);
                // 
                char* image_name = (char*)facet->material_param.texture.getName();
                Buffer file_name = make_Buffer_bystr(image_name);
                canonical_filename_Buffer(&file_name, TRUE);
                int img_no = 0;
                lt = search_key_tList(this->image_list, (char*)file_name.buf, 1);
                if (lt!=NULL) {
                    img_no = lt->ldat.id;
                }
                else {
                    PRINT_MESG("GLTFData::addMaterials: ERROR: lost image file (%s). this is coding miss!\n", (char*)file_name.buf);
                }
                free_Buffer(&file_name);
                //
                memset(buf, 0, LBUF);
                snprintf(buf, LBUF-1, JBXL_GLTF_MTLS_NAME_PBR, material_name, img_no);
                json_insert_parse(this->materials, buf);
                tJson* pbr = search_key_json(this->materials, "pbrMetallicRoughness", FALSE, this->material_no + 1);
                if (pbr!=NULL) {
                    this->addMaterialParameters(pbr, facet, img_no);
                }
                this->material_no++;
            }
        }
        facet = facet->next;
    }
    return;
}


/*
OpenSim (Blinn-Phong) のパラメータから PBR の smoothness (= 1 - roughness) を求める．

Unity 用の SelectOARShader.cs (URP) の GetSmoothness() と同じ表．どちらかを変更する場合は両方を直すこと．
  - OpenSim の Materials（Glossiness = SpecExp，Environment = EnvIntensity）が設定されている場合: Glossiness
  - それ以外はレガシーの Shiny から: なし 0.0，低 0.3，中 0.5，高 0.7（経験的な値）
*/
static float  _gltf_smoothness(MaterialParam* param)
{
    double specexp = param->getSpecExp();
    double envint  = param->getEnvironment();
    if (specexp>0.0 || envint>0.0) {
        if (specexp<0.0) specexp = 0.0;
        else if (specexp>1.0) specexp = 1.0;
        return (float)specexp;
    }

    static const float shiny_smoothness[4] = { 0.0f, 0.3f, 0.5f, 0.7f };
    int shiny = (int)(param->getShininess()*3.0 + 0.5);     // shininess = Shiny/3 (0, 1/3, 2/3, 1)
    if (shiny<0) shiny = 0;
    else if (shiny>3) shiny = 3;
    return shiny_smoothness[shiny];
}


/**
void  GLTFData::addMaterialParameters(tJson* pbr, MeshFacetNode* facet, int tex_no)

マテリアルのパラメータを設定する．
OpenSim (Blinn-Phong) のパラメータを glTF (PBR Metallic-Roughness) のパラメータに変換する．
変換の規則は Unity 用の SelectOARShader.cs (URP) と同じにしている．

@param pbr     マテリアルの pbrMetallicRoughness ノード
@param facet   マテリアルを持つ FACET
@param tex_no  ベースカラーのテクスチャ番号．グローの発光テクスチャに使用する．-1 なら使用しない．

glTF-2.0.html
    5.19. Material
*/
void  GLTFData::addMaterialParameters(tJson* pbr, MeshFacetNode* facet, int tex_no)
{
    char buf[LBUF];

    MaterialParam param  = facet->material_param;
    TextureParam texture = param.texture;

    char kind_obj   = param.getKind();
    bool hasAlpha   = texture.hasAlphaChannel();
    int  alpha_mode = texture.getAlphaMode();

    float red       = (float)texture.getColor(0);
    float green     = (float)texture.getColor(1);
    float blue      = (float)texture.getColor(2);
    float transp    = (float)texture.getColor(3);
    memset(buf, 0, LBUF);
    snprintf(buf, LBUF-1, JBXL_GLTF_MTLS_BCOLORF, red, green, blue, transp);
    json_insert_parse(pbr, buf);

    // OpenSim (Blinn-Phong) のマテリアルは金属ではない．
    // glTF では metallicFactor を省略すると 1.0（金属）になるため，常に 0.0 を出力する．
    memset(buf, 0, LBUF);
    snprintf(buf, LBUF-1, JBXL_GLTF_MTLS_METALF, 0.0f);
    json_insert_parse(pbr, buf);

    // 滑らかさ．地形は従来どおり roughnessFactor を出力しない（既定値 1.0）
    if (kind_obj!='E') {        // !Earth
        float smoothness = _gltf_smoothness(&param);
        memset(buf, 0, LBUF);
        snprintf(buf, LBUF-1, JBXL_GLTF_MTLS_ROUGHF, 1.0f - smoothness);
        json_insert_parse(pbr, buf);
    }

    //
    // light(?) は未対応
    //
    // tree_alpha_mask が true の場合，アルファモードが MASKING の木は MASK で出力する（oarconv のリンデンツリー）．
    // 木のマテリアルには，テクスチャのアルファの有無（hasAlphaChannel()）が設定されていない．これはマテリアルの
    // Base64 の符号化に含まれるので変更しない．木のテクスチャはアルファを持つものとして扱う．
    bool tree_mask = (kind_obj=='T' && this->tree_alpha_mask && alpha_mode==MATERIAL_ALPHA_MASKING);
    if ((kind_obj=='T' || kind_obj=='G') && !tree_mask) {       // Tree and Grass
        json_insert_parse(pbr->prev, "{\"alphaMode\":\"BLEND\"}");
    }
    else if (alpha_mode==MATERIAL_ALPHA_NONE) {
        json_insert_parse(pbr->prev, "{\"alphaMode\":\"OPAQUE\"}");
    }
    else if (alpha_mode==MATERIAL_ALPHA_BLENDING && hasAlpha) {
        json_insert_parse(pbr->prev, "{\"alphaMode\":\"BLEND\"}");
    }
    else if (alpha_mode==MATERIAL_ALPHA_MASKING && (hasAlpha || tree_mask)) {
        json_insert_parse(pbr->prev, "{\"alphaMode\":\"MASK\"}");
        // TextureParam の AlphaCutoff は 0〜1 の値（oarconv は OpenSim の AlphaMaskCutoff（0〜255）を 255 で割って設定する．
        // 木は 0.5）．glTF の alphaCutoff も 0〜1 なので，そのまま使う．alpha < cutoff の画素を描画しない点は glTF と同じ
        // （0 なら全ての画素を描画する）．
        float cutoff = (float)texture.getAlphaCutoff();
        memset(buf, 0, LBUF);
        snprintf(buf, LBUF-1, JBXL_GLTF_MTLS_CUTOFF, cutoff);
        json_insert_parse(pbr->prev, buf);
    }
    //else if (alpha_mode==MATERIAL_ALPHA_EMISSIVE) {
    //}
    else {
        if (transp<=0.99) {
            json_insert_parse(pbr->prev, "{\"alphaMode\":\"BLEND\"}");
        }
        else {
            json_insert_parse(pbr->prev, "{\"alphaMode\":\"OPAQUE\"}");
        }
    }

    // グロー: 色 × グロー を発光色にし，テクスチャがあればベースカラーのテクスチャを発光テクスチャにも使う
    float glow = (float)param.getGlow();
    if (glow>0.0) {
        memset(buf, 0, LBUF);
        snprintf(buf, LBUF-1, JBXL_GLTF_MTLS_EMISSIVE, glow*red, glow*green, glow*blue);
        json_insert_parse(pbr->prev, buf);
        if (tex_no>=0) {
            memset(buf, 0, LBUF);
            snprintf(buf, LBUF-1, JBXL_GLTF_MTLS_EMISSIVE_TEX, tex_no);
            json_insert_parse(pbr->prev, buf);
        }
    }

    // ライティングを受けない (KHR_materials_unlit) にするもの
    //   フルブライト．地形は対象外
    //   メッシュアバター（スキン付きメッシュ）の一般のオブジェクトで，Alpha ブレンドかつテクスチャに Alpha があるもの（髪など）．
    //   alphaMode は上で BLEND になっている．DAE 用の SelectOARShader.cs (URP) の IsUnlitTransparent() と同じ条件にすること．
    //   メッシュアバターの判定（MaterialParam::isAvatar()．oarconv の isMeshAvatarSkin()）は経験的なもので，
    //   スキンを持つメッシュをすべて対象にするため，人型以外（アニメッシュの NPC，馬等）も含まれる．
    // extensionsRequired には入れないので，未対応のビューアでは通常の PBR として表示される．
    bool avatar_trans = (param.isAvatar() && kind_obj=='O' && alpha_mode==MATERIAL_ALPHA_BLENDING && hasAlpha);
    if ((param.getBright()>0.5 && kind_obj!='E') || avatar_trans) {
        json_insert_parse(pbr->prev, JBXL_GLTF_MTLS_UNLIT);
        tJson* ext = search_key_json(this->json_data, "extensionsUsed", FALSE, 1);
        if (ext==NULL) {
            ext = json_append_array_key(this->json_data, "extensionsUsed");
            json_append_array_str_val(ext, JBXL_GLTF_EXT_UNLIT);
        }
    }

    DEBUG_MODE param.printParam(stderr);
    return;
}


void  GLTFData::addMeshes(MeshFacetNode* facet)
{
    if (facet==NULL) return;
    char buf[LBUF];
    int acsr_no = 0;

    tJson* primitives = json_append_array_key(this->meshes, "primitives");
    while (facet!=NULL) {
        // material_id が空 (テクスチャ名が無い) の場合は，material を持たないプリミティブにする
        int mtl_no = -1;
        char* material_name = (char*)facet->material_id.buf; 
        if (material_name!=NULL) {
            if (material_name[0]=='#') material_name++;
            //
            tList* lt = search_key_tList(this->material_list, material_name, 1);
            if (lt!=NULL) {
                mtl_no = lt->ldat.id;
            }
            else {
                PRINT_MESG("GLTFData::addMeshes: ERROR: lost material (%s). this is coding miss!\n", material_name);
                mtl_no = 0;
            }
        }
        //
        memset(buf, 0, LBUF);
        if (this->has_joints) {
            acsr_no = this->mesh_prim_no;
            if (mtl_no>=0) snprintf(buf, LBUF-1, JBXL_GLTF_MESHES_PRIM_JW, acsr_no, acsr_no+1, acsr_no+2, acsr_no+3, acsr_no+4, acsr_no+5, mtl_no);
            else           snprintf(buf, LBUF-1, JBXL_GLTF_MESHES_PRIM_JW_NOMTL, acsr_no, acsr_no+1, acsr_no+2, acsr_no+3, acsr_no+4, acsr_no+5);
            this->mesh_prim_no += 6;
        }
        else {
            acsr_no = this->mesh_prim_no;
            if (mtl_no>=0) snprintf(buf, LBUF-1, JBXL_GLTF_MESHES_PRIM, acsr_no, acsr_no+1, acsr_no+2, acsr_no+3, mtl_no);
            else           snprintf(buf, LBUF-1, JBXL_GLTF_MESHES_PRIM_NOMTL, acsr_no, acsr_no+1, acsr_no+2, acsr_no+3);
            this->mesh_prim_no += 4;
        }
        json_insert_parse(primitives, buf);

        this->mesh_no++;
        facet = facet->next;
    }
    return;
}


void  GLTFData::addSkins(void)
{
    if (!this->has_joints) return;
    char buf[LBUF];
    
    memset(buf, 0, LBUF);
    snprintf(buf, LBUF-1, JBXL_GLTF_SKINS, this->accessor_no);
    tJson* skn = json_insert_parse(skins, buf);

    // skeleton と joints は closeSolid() の addSkeletonNodes() で追加する
    this->shell_skin.skin = skn;
    this->skin_joints.push_back(this->shell_skin);
    this->shell_skin.skin     = NULL;
    this->shell_skin.skeleton = -1;
    this->shell_skin.joints.clear();

    this->skin_no++;
    return;
}


void  GLTFData::closeSolid(void)
{
    if (this->data_error) return;
    if (!this->has_skeleton_node && !this->skeletons.empty()) {
        this->addSkeletonNodes();
        this->has_skeleton_node = true;
        if (this->data_error) return;           // float で出力できない値がある
    }
    if (this->bin_buffer.buf==NULL && !this->bin_seq) {
        if (this->bin_mode==JBXL_GLTF_BIN_AOS) createBinDataAoS();
        else                                   createBinDataSoA();
    }

    if (this->skins->next==NULL) del_json_node(&this->skins);

    return;
}



///////////////////////////////////////////////////////////////////////////////////////////
//
// I: Index    unsigned int x 1
// V: Vertex   float        x 3
// N: Normal   float        x 3
// U: UVMap    float        x 2
// J: Joint    unsigned int x 4
// W: Weight   float        x 4
// M: Matrix   float        x 16
// n: Index Number
// m: Vertex Number


///////////////////////////////////////////////////////////////////////
// AoS

/**
AoS
    I(1)xn, {V(3), N(3), U(3), J(4), W(4)}xm ....... facet
    I(1)xn, {V(3), N(3), U(3), J(4), W(4)}xm ....... facet
    ......................................................
    I(1)xn, {V(3), N(3), U(3), J(4), W(4)}xm ....... facet

*/
void  GLTFData::addBufferViewsAoS(MeshFacetNode* facet)
{
    if (facet==NULL) return;

    char buf[LBUF];
    unsigned int float_size  = (unsigned int)sizeof(float);
    unsigned int uint_size   = (unsigned int)sizeof(unsigned int);
    unsigned int shortu_size = (unsigned int)sizeof(short unsigned int);

    unsigned int v_stride = float_size*8U;                                                      // V(3), N(3), U(2)
    unsigned int j_stride = v_stride + shortu_size*4U + float_size*4U;                          // V(3), N(3), u(2) + J(4), W(4)

    while (facet!=NULL) {
        // bufferview of indexies
        unsigned int i_length = (unsigned int)facet->num_index*uint_size;                       // I(1) x n
        memset(buf, 0, LBUF);
        snprintf(buf, LBUF-1, JBXL_GLTF_VIEWS_ELEMENT, 0, this->bin_offset, i_length);
        json_insert_parse(this->buffviews, buf);
        this->bin_offset += i_length;

        if (this->has_joints){
            // bufferview of vertex/normal/uvmap/weighted joints/weight
            unsigned int j_length = (unsigned int)facet->num_vertex*j_stride;                   // (V, N, U, J, W) x n
            memset(buf, 0, LBUF);
            snprintf(buf, LBUF-1, JBXL_GLTF_VIEWS, 0, this->bin_offset, j_length, j_stride);
            json_insert_parse(this->buffviews, buf);
            this->bin_offset += j_length;
        }
        else {
            // bufferview of vertex/normal/uvmap
            unsigned int v_length = (unsigned int)facet->num_vertex*v_stride;                   // (V, N, U) x n
            memset(buf, 0, LBUF);
            snprintf(buf, LBUF-1, JBXL_GLTF_VIEWS, 0, this->bin_offset, v_length, v_stride);
            json_insert_parse(this->buffviews, buf);
            this->bin_offset += v_length;
        }
        facet = facet->next;
    }
    return;
}


/**
AoS
    I(1)xn, {V(3), N(3), U(3), J(4), W(4)}xm ....... facet
    I(1)xn, {V(3), N(3), U(3), J(4), W(4)}xm ....... facet
    ......................................................
    I(1)xn, {V(3), N(3), U(3), J(4), W(4)}xm ....... facet

*/
void  GLTFData::addAccessorsAoS(MeshFacetNode* facet)
{
    if (facet==NULL) return;
    char buf[LBUF];

    unsigned int float_size  = (unsigned int)sizeof(float);
    unsigned int shortu_size = (unsigned int)sizeof(short unsigned int);

    while (facet!=NULL) {
        gltfFacetMinMax mm = getFacetMinMax(facet);

        // accessor of indexies
        memset(buf, 0, LBUF);
        snprintf(buf, LBUF-1, JBXL_GLTF_ACCESSORS, this->view_no, 0U, 5125, facet->num_index, "SCALAR");            // 5125: unsigned int
        json_insert_parse(this->accessors, buf);
        this->view_no++;
        this->accessor_no++;

        // accessors of vertex/normal/uvmap
        unsigned int offset = 0;
        memset(buf, 0, LBUF);
        snprintf(buf, LBUF-1, JBXL_GLTF_ACCESSORS_V3, this->view_no, 0U, 5126, facet->num_vertex, "VEC3",
                 mm.vertex_x_max, mm.vertex_y_max, mm.vertex_z_max, mm.vertex_x_min, mm.vertex_y_min, mm.vertex_z_min);
        json_insert_parse(this->accessors, buf);
        offset += float_size*3U;
        this->accessor_no++;
        //
        memset(buf, 0, LBUF);
        snprintf(buf, LBUF-1, JBXL_GLTF_ACCESSORS, this->view_no, offset, 5126, facet->num_vertex, "VEC3");         // 5126: float
        json_insert_parse(this->accessors, buf);
        offset += float_size*3U;
        this->accessor_no++;
        //
        memset(buf, 0, LBUF);
        snprintf(buf, LBUF-1, JBXL_GLTF_ACCESSORS, this->view_no, offset, 5126, facet->num_vertex, "VEC2");
        json_insert_parse(this->accessors, buf);
        offset += float_size*2U;
        this->accessor_no++;
        //
        if (this->has_joints) {
            // weighted joints
            memset(buf, 0, LBUF);
            snprintf(buf, LBUF-1, JBXL_GLTF_ACCESSORS, this->view_no, offset, 5123, facet->num_vertex, "VEC4");     // 5123: short unsigned int
            json_insert_parse(this->accessors, buf);
            offset += shortu_size*4U;
            this->accessor_no++;
            // weight value
            memset(buf, 0, LBUF);
            snprintf(buf, LBUF-1, JBXL_GLTF_ACCESSORS, this->view_no, offset, 5126, facet->num_vertex, "VEC4");
            json_insert_parse(this->accessors, buf);
            offset += float_size*4U;
            this->accessor_no++;
        }
        this->view_no++;
        facet = facet->next;
    }
    return;
}


/**
void  GLTFData::createBinDataSeqAoS(MeshFacetNode* facet, int shell_indexes, int shell_vertexes)

GLTFの Geometoryデータを AoS形式で 逐次作成し，this->bin_bufferに追加していく．
最終的に作成された this->bin_buffer はそのまま出力できる． 
this->shellNode は使用しない．
*/
void  GLTFData::createBinDataSeqAoS(MeshFacetNode* facet, int shell_indexes, int shell_vertexes)
{
    if (facet==NULL) return;

    unsigned int float_size  = (unsigned int)sizeof(float);
    unsigned int uint_size   = (unsigned int)sizeof(unsigned int);
    unsigned int shortu_size = (unsigned int)sizeof(short unsigned int);

    unsigned int j_length   = shortu_size*4U;
    unsigned int w_length   = float_size*4U;

    unsigned int temp_len = (unsigned int)shell_indexes*uint_size + (unsigned int)shell_vertexes*float_size*8U;     // I, V, N, U of the Shell
    if (this->has_joints) {
        temp_len += (unsigned int)shell_vertexes*(j_length + w_length);      // + J, W of the Shell
    }
    unsigned char* temp_buffer = (unsigned char*)malloc(temp_len);
    if (temp_buffer==NULL) {
        PRINT_MESG("GLTFData::createBinDataSeqAoS: ERROR: temp_buffer. no more memory.\n");
        return;
    }
    //
    if (this->bin_buffer.buf==NULL) {
        this->bin_buffer = make_Buffer(temp_len);
        if (this->bin_buffer.bufsz<=0) {
            PRINT_MESG("GLTFData::createBinDataSeqAoS: ERROR: bin_buffer. no more memory.\n");
            ::free(temp_buffer);
            return;
        }
    }
    //
    unsigned int offset   = 0U;

    while (facet!=NULL) {
        // binary of indexies
        unsigned int i_length = (unsigned int)facet->num_index*uint_size;
        memcpy((void*)(temp_buffer + offset), (void*)facet->data_index, i_length);
        offset += i_length;

        // binary of vertex/normal/uvmap
        float temp;
        for (int i=0; i<facet->num_vertex; i++) {       // x n
            temp = (float)facet->vertex_value[i].x;
            memcpy((void*)(temp_buffer + offset), (void*)&temp, float_size);
            offset += float_size;
            temp = (float)facet->vertex_value[i].y;
            memcpy((void*)(temp_buffer + offset), (void*)&temp, float_size);
            offset += float_size;
            temp = (float)facet->vertex_value[i].z;
            memcpy((void*)(temp_buffer + offset), (void*)&temp, float_size);
            offset += float_size;
            temp = (float)facet->normal_value[i].x;
            memcpy((void*)(temp_buffer + offset), (void*)&temp, float_size);
            offset += float_size;
            temp = (float)facet->normal_value[i].y;
            memcpy((void*)(temp_buffer + offset), (void*)&temp, float_size);
            offset += float_size;
            temp = (float)facet->normal_value[i].z;
            memcpy((void*)(temp_buffer + offset), (void*)&temp, float_size);
            offset += float_size;
            temp = (float)facet->texcrd_value[i].u;
            memcpy((void*)(temp_buffer + offset), (void*)&temp, float_size);
            offset += float_size;
            temp = 1.0f - (float)facet->texcrd_value[i].v;
            memcpy((void*)(temp_buffer + offset), (void*)&temp, float_size);
            offset += float_size;

            if (this->has_joints) {
                unsigned int total = 0;
                unsigned int jnum  = (facet->weight_value!=NULL) ? (unsigned int)facet->weight_value[i].get_size() : 0U;   // weight の無い FACET は 0
                int wcount = 0;
                for (unsigned int j=0; j<jnum; j++) {   // j: joint番号
                    unsigned int w = (unsigned int)facet->weight_value[i].get_value(j);
                    if (w!=0) wcount++;
                    total += w;
                }
                if (wcount>4) PRINT_MESG("GLTFData::createBinDataSeqAoS: WARNING: more than 4 weighted joints (%d)\n", wcount);

                short unsigned int weight_index[4];
                float              weight_value[4];
                memset(weight_index, 0, j_length);
                memset(weight_value, 0, w_length);

                if (total!=0) {
                    unsigned int jcnt = 0;
                    int jord = 0;
                    tList* jl = this->joints_list;
                    if (jl!=NULL) jl = jl->next;
                    //
                    while (jl!=NULL && jord<(int)this->num_joints) {      // JOINTS_0 は 0〜num_joints-1
                        int jnt = jl->ldat.id;
                        if (jnt>=0 && jnt<facet->weight_value[i].get_size()) {
                            unsigned int w = (unsigned int)facet->weight_value[i].get_value(jnt);
                            if (w!=0) {
                                weight_index[jcnt] = (short unsigned int)(jord);
                                weight_value[jcnt] = (float)w/(float)total;
                                jcnt++;
                                if (jcnt>=4) break;
                            }
                        }
                        jord++;
                        jl = jl->next;
                    }
                }
                memcpy((void*)(temp_buffer + offset), (void*)weight_index, j_length);
                offset += j_length;
                memcpy((void*)(temp_buffer + offset), (void*)weight_value, w_length);
                offset += w_length;
            }
        }
        facet = facet->next;
    }
    //
    cat_b2Buffer(temp_buffer, &(this->bin_buffer), temp_len);
    ::free(temp_buffer);

    return;
}



///////////////////////////////////////////////////////////////////////
// SoA

/**
SoA
    Ixn, Vxm, Nxm, Uxm, Jxm ,Wxm ...... facet
    Ixn, Vxm, Nxm, Uxm, Jxm ,Wxm ...... facet
    .........................................
    Ixn, Vxm, Nxm, Uxm, Jxm ,Wxm ...... facet

*/
void  GLTFData::addBufferViewsSoA(MeshFacetNode* facet)
{
    if (facet==NULL) return;
    char buf[LBUF];

    unsigned int length = 0;
    unsigned int float_size  = (unsigned int)sizeof(float);
    unsigned int uint_size   = (unsigned int)sizeof(unsigned int);
    unsigned int shortu_size = (unsigned int)sizeof(short unsigned int);

    while (facet!=NULL) {
        // bufferview of indexies
        length = (unsigned int)facet->num_index*uint_size;
        memset(buf, 0, LBUF);
        snprintf(buf, LBUF-1, JBXL_GLTF_VIEWS_ELEMENT, 0, this->bin_offset, length);
        json_insert_parse(this->buffviews, buf);
        this->bin_offset += length;

        // bufferview of vertex
        length = (unsigned int)facet->num_vertex*float_size*3U;
        memset(buf, 0, LBUF);
        snprintf(buf, LBUF-1, JBXL_GLTF_VIEWS, 0, this->bin_offset, length, float_size*3U);
        json_insert_parse(this->buffviews, buf);
        this->bin_offset += length;

        // bufferview of normal
        length = (unsigned int)facet->num_vertex*float_size*3U;
        memset(buf, 0, LBUF);
        snprintf(buf, LBUF-1, JBXL_GLTF_VIEWS, 0, this->bin_offset, length, float_size*3U);
        json_insert_parse(this->buffviews, buf);
        this->bin_offset += length;

        // bufferview of uvmap
        length = (unsigned int)facet->num_vertex*float_size*2U;
        memset(buf, 0, LBUF);
        snprintf(buf, LBUF-1, JBXL_GLTF_VIEWS, 0, this->bin_offset, length, float_size*2U);
        json_insert_parse(this->buffviews, buf);
        this->bin_offset += length;

        if (this->has_joints) {
            // weighted joint number 
            length = (unsigned int)facet->num_vertex*shortu_size*4U;
            memset(buf, 0, LBUF);
            snprintf(buf, LBUF-1, JBXL_GLTF_VIEWS, 0, this->bin_offset, length, shortu_size*4U);
            json_insert_parse(this->buffviews, buf);
            this->bin_offset += length;

            // weight value
            length = (unsigned int)facet->num_vertex*float_size*4U;
            memset(buf, 0, LBUF);
            snprintf(buf, LBUF-1, JBXL_GLTF_VIEWS, 0, this->bin_offset, length, float_size*4U);
            json_insert_parse(this->buffviews, buf);
            this->bin_offset += length;
        }
        facet = facet->next;
    }
    return;
}


void  GLTFData::addAccessorsSoA(MeshFacetNode* facet)
{
    if (facet==NULL) return;
    char buf[LBUF];

    while (facet!=NULL) {
        gltfFacetMinMax mm = getFacetMinMax(facet);

        // accessor of indexies
        memset(buf, 0, LBUF);
        snprintf(buf, LBUF-1, JBXL_GLTF_ACCESSORS, this->view_no, 0U, 5125, facet->num_index, "SCALAR");        // 5125: unsigned int
        json_insert_parse(this->accessors, buf);
        this->view_no++;
        this->accessor_no++;

        // accessors of vertex/normal/uvmap
        memset(buf, 0, LBUF);
        snprintf(buf, LBUF-1, JBXL_GLTF_ACCESSORS_V3, this->view_no, 0U, 5126, facet->num_vertex, "VEC3",
                 mm.vertex_x_max, mm.vertex_y_max, mm.vertex_z_max, mm.vertex_x_min, mm.vertex_y_min, mm.vertex_z_min);
        json_insert_parse(this->accessors, buf);
        this->view_no++;
        this->accessor_no++;
        //
        memset(buf, 0, LBUF);
        snprintf(buf, LBUF-1, JBXL_GLTF_ACCESSORS, this->view_no, 0U, 5126, facet->num_vertex, "VEC3");         // 5126: floaat
        json_insert_parse(this->accessors, buf);
        this->view_no++;
        this->accessor_no++;
        //
        memset(buf, 0, LBUF);
        snprintf(buf, LBUF-1, JBXL_GLTF_ACCESSORS, this->view_no, 0U, 5126, facet->num_vertex, "VEC2");
        json_insert_parse(this->accessors, buf);
        this->view_no++;
        this->accessor_no++;
        
        if (this->has_joints) {
            // weighted joints
            memset(buf, 0, LBUF);
            snprintf(buf, LBUF-1, JBXL_GLTF_ACCESSORS,  this->view_no, 0U, 5123, facet->num_vertex, "VEC4");    // 5123: short unsigned int
            json_insert_parse(this->accessors, buf);
            this->view_no++;
            this->accessor_no++;
            // weight value
            memset(buf, 0, LBUF);
            snprintf(buf, LBUF-1, JBXL_GLTF_ACCESSORS,  this->view_no, 0U, 5126, facet->num_vertex, "VEC4");
            json_insert_parse(this->accessors, buf);
            this->view_no++;
            this->accessor_no++;
        }

        facet = facet->next;
    }
    return;
}


/**
void  GLTFData::createBinDataSeqSoA(MeshFacetNode* facet, int shell_indexes, int shell_vertexes)

GLTFの Geometoryデータを SoA形式で 逐次作成し，this->bin_bufferに追加していく．
最終的に作成された this->bin_buffer はそのまま出力できる． 
this->shellNode は使用しない．

SoA
    Ixn, Vxm, Nxm, Uxm, Jxm ,Wxm ...... facet
    Ixn, Vxm, Nxm, Uxm, Jxm ,Wxm ...... facet
    .........................................
    Ixn, Vxm, Nxm, Uxm, Jxm ,Wxm ...... facet

*/
void  GLTFData::createBinDataSeqSoA(MeshFacetNode* facet, int shell_indexes, int shell_vertexes)
{
    if (facet==NULL) return;

    unsigned int float_size  = (unsigned int)sizeof(float);
    unsigned int uint_size   = (unsigned int)sizeof(unsigned int);
    unsigned int shortu_size = (unsigned int)sizeof(short unsigned int);

    unsigned int j_length = shortu_size*4U;
    unsigned int w_length = float_size*4U;

    unsigned int temp_len = (unsigned int)shell_indexes*uint_size + (unsigned int)shell_vertexes*float_size*8U;     // I, V, N, U of the Shell
    if (this->has_joints) {
        temp_len += (unsigned int)shell_vertexes*(j_length + w_length);      // + J, W of the Shell
    }
    unsigned char* temp_buffer = (unsigned char*)malloc(temp_len);
    if (temp_buffer==NULL) {
        PRINT_MESG("GLTFData::createBinDataSeqSoA: ERROR: temp_buffer. no more memory.\n");
        return;
    }
    //
    if (this->bin_buffer.buf==NULL) {
        this->bin_buffer = make_Buffer(temp_len);
        if (this->bin_buffer.bufsz<=0) {
            PRINT_MESG("GLTFData::createBinDataSeqSoA: ERROR: bin_buffer. no more memory.\n");
            ::free(temp_buffer);
            return;
        }
    }
    //
    unsigned int offset   = 0U;

    while (facet!=NULL) {
        // binary of indexies
        unsigned int i_length = (unsigned int)facet->num_index*sizeof(unsigned int);
        memcpy((void*)(temp_buffer + offset), (void*)facet->data_index, i_length);
        offset += i_length;

        // binary of vertex/normal/uvmap
        float temp;
        for (int i=0; i<facet->num_vertex; i++) {       // x n
            temp = (float)facet->vertex_value[i].x;
            memcpy((void*)(temp_buffer + offset), (void*)&temp, float_size);
            offset += float_size;
            temp = (float)facet->vertex_value[i].y;
            memcpy((void*)(temp_buffer + offset), (void*)&temp, float_size);
            offset += float_size;
            temp = (float)facet->vertex_value[i].z;
            memcpy((void*)(temp_buffer + offset), (void*)&temp, float_size);
            offset += float_size;
        }

        for (int i=0; i<facet->num_vertex; i++) {
            temp = (float)facet->normal_value[i].x;
            memcpy((void*)(temp_buffer + offset), (void*)&temp, float_size);
            offset += float_size;
            temp = (float)facet->normal_value[i].y;
            memcpy((void*)(temp_buffer + offset), (void*)&temp, float_size);
            offset += float_size;
            temp = (float)facet->normal_value[i].z;
            memcpy((void*)(temp_buffer + offset), (void*)&temp, float_size);
            offset += float_size;
        }

        for (int i=0; i<facet->num_texcrd; i++) {
            temp = (float)facet->texcrd_value[i].u;
            memcpy((void*)(temp_buffer + offset), (void*)&temp, float_size);
            offset += float_size;
            temp = 1.0f - (float)facet->texcrd_value[i].v;
            memcpy((void*)(temp_buffer + offset), (void*)&temp, float_size);
            offset += float_size;
        }

        if (this->has_joints) {
            // weighted joints
            for (int i=0; i<facet->num_vertex; i++) {
                unsigned int total = 0;
                unsigned int jnum  = (facet->weight_value!=NULL) ? (unsigned int)facet->weight_value[i].get_size() : 0U;   // weight の無い FACET は 0
                int wcount = 0;
                for (unsigned int j=0; j<jnum; j++) {
                    unsigned int w =  (unsigned int)facet->weight_value[i].get_value(j);
                    if (w!=0) wcount++;
                    total += w;
                }
                if (wcount>4) PRINT_MESG("GLTFData::createBinDataSeqSoA: WARNING: more than 4 weighted joints (%d)\n", wcount);

                short unsigned int weight_index[4];
                memset(weight_index, 0, j_length);

                if (total!=0) {
                    unsigned int jcnt = 0;
                    int jord = 0;
                    tList* jl = this->joints_list;
                    if (jl!=NULL) jl = jl->next;
                    //
                    while (jl!=NULL && jord<(int)this->num_joints) {      // JOINTS_0 は 0〜num_joints-1
                        int jnt = jl->ldat.id;
                        if (jnt>=0 && jnt<facet->weight_value[i].get_size()) {
                            unsigned int w = (unsigned int)facet->weight_value[i].get_value(jnt);
                            if (w!=0) {
                                weight_index[jcnt] = (short unsigned int)(jord);
                                jcnt++;
                                if (jcnt>=4) break;
                            }
                        }
                        jord++;
                        jl = jl->next;
                    }
                }
                memcpy((void*)(temp_buffer + offset), (void*)weight_index, j_length);
                offset += j_length;
            }
            // weight value
            for (int i=0; i<facet->num_vertex; i++) {
                unsigned int total = 0;
                unsigned int jnum  = (facet->weight_value!=NULL) ? (unsigned int)facet->weight_value[i].get_size() : 0U;
                for (unsigned int j=0; j<jnum; j++) {
                    total += (unsigned int)facet->weight_value[i].get_value(j);
                }
                float weight_value[4];
                memset(weight_value, 0, w_length);

                if (total!=0) {
                    unsigned int jcnt = 0;
                    int jord = 0;
                    tList* jl = this->joints_list;
                    if (jl!=NULL) jl = jl->next;
                    //
                    while (jl!=NULL && jord<(int)this->num_joints) {      // JOINTS_0 と同じ順で数える
                        int jnt = jl->ldat.id;
                        if (jnt>=0 && jnt<facet->weight_value[i].get_size()) {
                            unsigned int w = (unsigned int)facet->weight_value[i].get_value(jnt);
                            if (w!=0) {
                                weight_value[jcnt] = (float)w/(float)total;
                                jcnt++;
                                if (jcnt>=4) break;
                            }
                        }
                        jord++;
                        jl = jl->next;
                    }
                }
                memcpy((void*)(temp_buffer + offset), (void*)weight_value, w_length);
                offset += w_length;
            }
        }
        facet = facet->next;
    }
    //
    cat_b2Buffer(temp_buffer, &(this->bin_buffer), temp_len);
    ::free(temp_buffer);

    return;
}



/////////////////////////////////////////////////////////////////////////////////////
// Create all bin data at once

/**
void  GLTFData::createShellGeometryData(MeshFacetNode* facet, int shell_indexes, int shell_vertexes, SkinJointData* skin_joint, AffineTrans<double>* ue_trans)

SHELL毎に呼び出され，SHELL中の全FACETのジオメトリ情報を this->shellNode に格納する．

@param  facet           SHELL中の FACETの先頭データ．
@param  shell_indexes   SHELL中の indexデータの総数．
@param  shell_vetexes   SHELL中の vertexデータの総数．
@param  skin_joint      SHELLの Joint情報へのポインタ．
@param  ue_trans        UE5 Bug 修正用 Affine変換行列．addNode() で変換した分を元に戻すための逆行列．
*/
void  GLTFData::createShellGeometryData(MeshFacetNode* facet, int shell_indexes, int shell_vertexes, SkinJointData* skin_joint, AffineTrans<double>* ue_trans)
{
    unsigned int float_size  = (unsigned int)sizeof(float);
    unsigned int uint_size   = (unsigned int)sizeof(unsigned int);
    unsigned int shortu_size = (unsigned int)sizeof(short unsigned int);

    unsigned int j_length = shortu_size*4U;
    unsigned int w_length = float_size*4U;

    GLTFShellNode* shell_node  = new GLTFShellNode();
    shell_node->shell_indexes  = shell_indexes;
    shell_node->shell_vertexes = shell_vertexes;

    shell_node->vi = (unsigned int*) malloc(uint_size*(size_t)Max(shell_indexes, 1));      // サイズは checkShellSize() で確認済み
    shell_node->vv = newArray<Vector<float> >(shell_vertexes);
    shell_node->vn = newArray<Vector<float> >(shell_vertexes);
    shell_node->vu = newArray<UVMap<float> >(shell_vertexes);
    if (this->has_joints) {
        shell_node->vj = newArray<Vector4<short unsigned int> >(shell_vertexes);
        shell_node->vw = newArray<Vector4<float> >(shell_vertexes);
        shell_node->num_joints = this->num_joints;      // SHELL 毎にジョイントの数は異なる．BINデータの作成時に使用する
        shell_node->vm = (float*)malloc((size_t)float_size*16U*shell_node->num_joints);
    }
    //
    if ((shell_indexes>0 && shell_node->vi==NULL) ||
        (shell_vertexes>0 && (shell_node->vv==NULL || shell_node->vn==NULL || shell_node->vu==NULL))) {
        PRINT_MESG("GLTFData::createShellGeomertyData: ERROR: no more memory.\n");
        this->data_error = true;
        delete(shell_node);
        return;
    }
    if (this->has_joints) {
        if ((shell_vertexes>0 && (shell_node->vj==NULL || shell_node->vw==NULL)) || shell_node->vm==NULL) {
            PRINT_MESG("GLTFData::createShellGeomertyData: ERROR: no more memory.\n");
            this->data_error = true;
            delete(shell_node);
            return;
        }
    }

    //
    MeshFacetNode* temp_facet = facet;
    while (temp_facet!=NULL) {
        shell_node->num_facets++;        // この SHELLにある FACETの数を数える
        temp_facet = temp_facet->next;
    }
    shell_node->facet_index  = (unsigned int*)malloc(shell_node->num_facets*uint_size);
    shell_node->facet_vertex = (unsigned int*)malloc(shell_node->num_facets*uint_size);
    if (shell_node->num_facets>0 && (shell_node->facet_index==NULL || shell_node->facet_vertex==NULL)) {
        PRINT_MESG("GLTFData::createShellGeomertyData: ERROR: no more memory.\n");
        this->data_error = true;
        delete(shell_node);
        return;
    }

    float mag_fac = 1.0f;
    if (this->engine==JBXL_3D_ENGINE_UNITY) {
        mag_fac = 1.0f;
    }

    unsigned int index_offset  = 0;
    unsigned int vertex_offset = 0;
    unsigned int facet_no      = 0;

    while (facet!=NULL) {
        // save index and vertex number
        shell_node->facet_index [facet_no] = facet->num_index;
        shell_node->facet_vertex[facet_no] = facet->num_vertex;
        facet_no++;

        // indexies
        for (int i=0; i<facet->num_index; i++) {
            shell_node->vi[index_offset + i] = facet->data_index[i];
        }
        index_offset += facet->num_index;

        // vertex/normal/uvmap
        for (int i=0; i<facet->num_vertex; i++) {
            shell_node->vv[vertex_offset + i]   = facet->vertex_value[i] * mag_fac;
            shell_node->vn[vertex_offset + i]   = facet->normal_value[i];
            shell_node->vu[vertex_offset + i].u = (float)facet->texcrd_value[i].u;
            shell_node->vu[vertex_offset + i].v = 1.0f - (float)facet->texcrd_value[i].v;
        }

        if (this->has_joints && facet->weight_value==NULL) {     // weight の無い FACET
            for (int i=0; i<facet->num_vertex; i++) {
                for (int j=0; j<4; j++) {
                    shell_node->vj[vertex_offset + i].element(j+1) = 0;
                    shell_node->vw[vertex_offset + i].element(j+1) = 0.0f;
                }
            }
        }
        else if (this->has_joints) {
            for (int i=0; i<facet->num_vertex; i++) {
                unsigned int total = 0;
                unsigned int jnum  = (unsigned int)facet->weight_value[i].get_size();
                int wcount = 0;
                for (unsigned int j=0; j<jnum; j++) {
                    unsigned int w = (unsigned int)facet->weight_value[i].get_value(j);
                    if (w>0) wcount++;
                    total += w;
                }
                if (wcount>4) {
                    PRINT_MESG("GLTFData::createShellGeomertyData: WARNING: more than 4 weighted joints (%d)\n", wcount);
                }
                //
                short unsigned int weight_index[4];
                float              weight_value[4];
                memset(weight_index, 0, j_length);
                memset(weight_value, 0, w_length);
                if (total!=0) {
                    unsigned int jcnt = 0;
                    int jord = 0;
                    tList* jl = this->joints_list;
                    if (jl!=NULL) jl = jl->next;
                    //
                    while (jl!=NULL && jord<(int)this->num_joints) {      // JOINTS_0 は 0〜num_joints-1
                        int jnt = jl->ldat.id;
                        if (jnt>=0 && jnt<facet->weight_value[i].get_size()) {
                            unsigned int w = (unsigned int)facet->weight_value[i].get_value(jnt);
                            if (w!=0) {
                                weight_index[jcnt] = (short unsigned int)(jord);
                                weight_value[jcnt] = (float)w/(float)total;
                                jcnt++;
                                if (jcnt>=4) break;
                            }
                        }
                        jord++;
                        jl = jl->next;
                    }
                }

                // weighted joints and weight value
                for (int j=0; j<4; j++) {
                    shell_node->vj[vertex_offset + i].element(j+1) = weight_index[j];
                    shell_node->vw[vertex_offset + i].element(j+1) = weight_value[j];
                }
            } 
        }
        vertex_offset += facet->num_vertex;
        facet = facet->next;
    }
    
    // Inverse Bind Matrix
    // joints_list の要素数と num_joints，各 id の範囲は addShell() の checkSkinJoints() で確認済み．
    if (this->has_joints) {
        int jord = 0;
        tList* jl = this->joints_list;
        if (jl!=NULL) jl = jl->next;
        while (jl!=NULL && jord<(int)this->num_joints) {     // vm は num_joints 個分
            int jnt = jl->ldat.id;
            if (skin_joint==NULL || jnt<0 || jnt>=skin_joint->num_joints) {     // 確認済みなので通常は起きない
                PRINT_MESG("GLTFData::createShellGeomertyData: ERROR: invalid joint number (%d)\n", jnt);
                this->data_error = true;
                delete(shell_node);
                return;
            }
            // IBM (行列のまま計算する．_get_ibm_matrix() を参照)
            double ibm[4][4];
            AffineTrans<double>* ue = (this->engine==JBXL_3D_ENGINE_UE) ? ue_trans : NULL;    // for UE5 Bug
            if (!_get_ibm_matrix(skin_joint, jnt, ue, ibm) || !_float_matrix4(ibm)) {      // float に変換できない値はキャストしない
                PRINT_MESG("GLTFData::createShellGeomertyData: ERROR: inverse bind matrix is not finite or out of float range, or no more memory.\n");
                this->data_error = true;
                delete(shell_node);
                return;
            }

            int ks = (int)jord*16;
            for (int j=0; j<4; j++) {
                for (int i=0; i<4; i++) {
                    shell_node->vm[ks + j*4 + i] = (float)ibm[i][j];
                }
            }
            jord++;
            jl = jl->next;
        }
        if (jord!=(int)this->num_joints) {      // 確認済みなので通常は起きない
            PRINT_MESG("GLTFData::createShellGeomertyData: ERROR: number of joints mismatch (%d != %u)\n", jord, this->num_joints);
            this->data_error = true;
            delete(shell_node);
            return;
        }
    }

    // shell_node をリストの最後に繋げる
    GLTFShellNode* prv = NULL;
    GLTFShellNode* ptr = this->shellNode;
    while(ptr!=NULL) {
        prv = ptr;
        ptr = ptr->next;
    }
    if (prv==NULL) this->shellNode = shell_node;
    else           prv->next       = shell_node;
    return;
}


/**
void  GLTFData::createBinDataAoS(void)

GLTFの this->shell_node に格納された Geometoryデータを AoS形式で this->bin_bufferに格納する．
this->shell_node 中の Geometory データは，予め createShellGeometryData() で計算しておく必要がある．
this->bin_buffer はそのまま出力できる． 
*/
void  GLTFData::createBinDataAoS(void)
{
    unsigned int float_size  = (unsigned int)sizeof(float);
    unsigned int uint_size   = (unsigned int)sizeof(unsigned int);
    unsigned int shortu_size = (unsigned int)sizeof(short unsigned int);

    unsigned int j_length = shortu_size*4U;
    unsigned int w_length = float_size*4U;

    // ジョイントの有無と数は SHELL 毎に異なるので，SHELL 毎に計算する
    unsigned int buffer_len = 0;
    GLTFShellNode*  shell_node = this->shellNode;
    while (shell_node!=NULL) {
        buffer_len += shell_node->shell_indexes*uint_size + shell_node->shell_vertexes*float_size*8U;    // I, V, N, U of the Shell
        if (shell_node->vj!=NULL && shell_node->vw!=NULL) {
            buffer_len += shell_node->shell_vertexes*(j_length + w_length);                             //+ J, W of the Shell
        }
        if (shell_node->vm!=NULL) {
            buffer_len += shell_node->num_joints*float_size*16U;                                         //+ M of the Shell
        }
        shell_node = shell_node->next;
    }
    this->bin_buffer = make_Buffer(buffer_len);
    if (this->bin_buffer.buf==NULL) {
        PRINT_MESG("GLTFData::createBinDataAoS: ERROR: No more memory.\n");
        return;
    }

    shell_node = this->shellNode;
    while (shell_node!=NULL) {             // 全SHELL
        unsigned int i_offset = 0;
        unsigned int v_offset = 0;
        for (unsigned int f=0; f<shell_node->num_facets; f++) {      // SHELL中の FACET
            // binary of indexies
            unsigned int i_length = shell_node->facet_index[f] * uint_size;
            cat_b2Buffer(shell_node->vi + i_offset, &(this->bin_buffer), i_length);
            i_offset += shell_node->facet_index[f];

            for (unsigned int i=0; i<shell_node->facet_vertex[f]; i++) {
                // vertex
                cat_b2Buffer(&shell_node->vv[v_offset + i].x, &(this->bin_buffer), float_size);
                cat_b2Buffer(&shell_node->vv[v_offset + i].y, &(this->bin_buffer), float_size);
                cat_b2Buffer(&shell_node->vv[v_offset + i].z, &(this->bin_buffer), float_size);
                // normal
                cat_b2Buffer(&shell_node->vn[v_offset + i].x, &(this->bin_buffer), float_size);
                cat_b2Buffer(&shell_node->vn[v_offset + i].y, &(this->bin_buffer), float_size);
                cat_b2Buffer(&shell_node->vn[v_offset + i].z, &(this->bin_buffer), float_size);
                // uvmap
                cat_b2Buffer(&shell_node->vu[v_offset + i].u, &(this->bin_buffer), float_size);
                cat_b2Buffer(&shell_node->vu[v_offset + i].v, &(this->bin_buffer), float_size);

                if (shell_node->vj!=NULL && shell_node->vw!=NULL) {     // ジョイントを持つ SHELL
                    // weighted joint
                    for (int j=1; j<=4; j++) {
                        cat_b2Buffer(&shell_node->vj[v_offset + i].element(j), &(this->bin_buffer), shortu_size);
                    }
                    // weight value
                    for (int j=1; j<=4; j++) {
                        cat_b2Buffer(&shell_node->vw[v_offset + i].element(j), &(this->bin_buffer), float_size);
                    }
                }
            }
            v_offset += shell_node->facet_vertex[f];
        }

        if (shell_node->vm!=NULL) {
            // Inverse Bind Matrix (この SHELL のジョイントの数)
            for (unsigned int i=0; i<shell_node->num_joints*16U; i++) {
                cat_b2Buffer(&shell_node->vm[(int)i], &(this->bin_buffer), float_size);
            } 
        }

        shell_node = shell_node->next;
    }
    return;
}


/**
void  GLTFData::createBinDataSoA(void)

GLTFの this->shell_node に格納された Geometoryデータを SoA形式で this->bin_bufferに格納する．
this->shell_node 中の Geometory データは，予め createShellGeometryData() で計算しておく必要がある．
this->bin_buffer はそのまま出力できる． 
*/
void  GLTFData::createBinDataSoA(void)
{
    unsigned int float_size  = (unsigned int)sizeof(float);
    unsigned int uint_size   = (unsigned int)sizeof(unsigned int);
    unsigned int shortu_size = (unsigned int)sizeof(short unsigned int);

    unsigned int j_length = shortu_size*4U;
    unsigned int w_length = float_size*4U;

    // ジョイントの有無と数は SHELL 毎に異なるので，SHELL 毎に計算する
    unsigned int buffer_len = 0;
    GLTFShellNode*  shell_node = this->shellNode;
    while (shell_node!=NULL) {
        buffer_len += shell_node->shell_indexes*uint_size + shell_node->shell_vertexes*float_size*8U;    // I, V, N, U of the Shell
        if (shell_node->vj!=NULL && shell_node->vw!=NULL) {
            buffer_len += shell_node->shell_vertexes*(j_length + w_length);                             //+ J, W of the Shell
        }
        if (shell_node->vm!=NULL) {
            buffer_len += shell_node->num_joints*float_size*16U;                                         //+ M of the Shell
        }
        shell_node = shell_node->next;
    }
    this->bin_buffer = make_Buffer(buffer_len);
    if (this->bin_buffer.buf==NULL) {
        PRINT_MESG("GLTFData::createBinDataSoA: ERROR: No more memory.\n");
        return;
    }

    shell_node = this->shellNode;
    while (shell_node!=NULL) {             // 全SHELL
        unsigned int i_offset = 0;
        unsigned int v_offset = 0;
        for (unsigned int f=0; f<shell_node->num_facets; f++) {      // SHELL中の FACET
            // binary of indexies
            unsigned int i_length = shell_node->facet_index[f] * uint_size;
            cat_b2Buffer(shell_node->vi + i_offset, &(this->bin_buffer), i_length);
            i_offset += shell_node->facet_index[f];

            // vertex
            for (unsigned int i=0; i<shell_node->facet_vertex[f]; i++) {
                cat_b2Buffer(&shell_node->vv[v_offset + i].x, &(this->bin_buffer), float_size);
                cat_b2Buffer(&shell_node->vv[v_offset + i].y, &(this->bin_buffer), float_size);
                cat_b2Buffer(&shell_node->vv[v_offset + i].z, &(this->bin_buffer), float_size);
            }
            // normal
            for (unsigned int i=0; i<shell_node->facet_vertex[f]; i++) {
                cat_b2Buffer(&shell_node->vn[v_offset + i].x, &(this->bin_buffer), float_size);
                cat_b2Buffer(&shell_node->vn[v_offset + i].y, &(this->bin_buffer), float_size);
                cat_b2Buffer(&shell_node->vn[v_offset + i].z, &(this->bin_buffer), float_size);
            }
            // uvmap
            for (unsigned int i=0; i<shell_node->facet_vertex[f]; i++) {
                cat_b2Buffer(&shell_node->vu[v_offset + i].u, &(this->bin_buffer), float_size);
                cat_b2Buffer(&shell_node->vu[v_offset + i].v, &(this->bin_buffer), float_size);
            }

            if (shell_node->vj!=NULL && shell_node->vw!=NULL) {     // ジョイントを持つ SHELL
                // weighted joints
                for (unsigned int i=0; i<shell_node->facet_vertex[f]; i++) {
                    for (int j=1; j<=4; j++) {
                        short unsigned int jnt = shell_node->vj[v_offset + i].element(j);
                        cat_b2Buffer(&jnt, &(this->bin_buffer), shortu_size);
                    }
                }
                // weight value
                for (unsigned int i=0; i<shell_node->facet_vertex[f]; i++) {
                    for (int j=1; j<=4; j++) {
                        float wgt = (float)shell_node->vw[v_offset + i].element(j);
                        cat_b2Buffer(&wgt, &(this->bin_buffer), float_size);
                    }
                }
            }
            v_offset += shell_node->facet_vertex[f];
        }

        if (shell_node->vm!=NULL) {
            // Inverse Bind Matrix (この SHELL のジョイントの数)
            for (unsigned int i=0; i<shell_node->num_joints*16U; i++) {
                cat_b2Buffer(&shell_node->vm[(int)i], &(this->bin_buffer), float_size);
            }
        }

        shell_node = shell_node->next;
    }
    return;
}


///////////////////////////////////////////////////////////////////////
// Inverse Bind Matrix

void  GLTFData::addBufferViewsIBM(void)
{
    char buf[LBUF];
    unsigned int float_size = (unsigned int)sizeof(float);

    // 4x4 matrix
    unsigned int length = float_size*16U*this->num_joints;
    memset(buf, 0, LBUF);
    snprintf(buf, LBUF-1, JBXL_GLTF_VIEWS_DATA, 0, this->bin_offset, length);
    json_insert_parse(this->buffviews, buf);
    this->bin_offset += length;
}


void  GLTFData::addAccessorsIBM(void)
{
    char buf[LBUF];

    memset(buf, 0, LBUF);
    snprintf(buf, LBUF-1, JBXL_GLTF_ACCESSORS, this->view_no, 0U, 5126, this->num_joints, "MAT4");
    json_insert_parse(this->accessors, buf);

    this->accessor_no++;
    this->mesh_prim_no++;
    this->view_no++;
}


void  GLTFData::createBinDataIBM(SkinJointData* skin_joint, AffineTrans<double>* ue_trans)
{
    if (skin_joint==NULL) return;
    unsigned int float_size = (unsigned int)sizeof(float);

    tList* jl = this->joints_list;
    if (jl!=NULL) jl = jl->next;
    while (jl!=NULL) {
        int jnt = jl->ldat.id;
        // IBM (行列のまま計算する．_get_ibm_matrix() を参照)
        double ibm[4][4];
        AffineTrans<double>* ue = (this->engine==JBXL_3D_ENGINE_UE) ? ue_trans : NULL;    // for UE5 Bug
        if (!_get_ibm_matrix(skin_joint, jnt, ue, ibm) || !_float_matrix4(ibm)) {      // float に変換できない値はキャストしない．data_error なので出力しない
            PRINT_MESG("GLTFData::createBinDataIBM: ERROR: inverse bind matrix is not finite or out of float range, or no more memory.\n");
            this->data_error = true;
            return;
        }

        for (int j=0; j<4; j++) {
            for (int i=0; i<4; i++) {
                float val = (float)ibm[i][j];
                cat_b2Buffer(&val, &(this->bin_buffer), float_size);
            }
        }
        jl = jl->next;
    }
    return;
}



//////////////////////////////////////////////////////////////////////////////////////////
// Output
//

/**
bool  GLTFData::outputFile(const char* fname, const char* out_dirn, const char* tex_dirn, const char* bin_dirn)

glTF (out_dirn + 正規化した fname + ".gltf" と out_dirn + bin_dirn + fname + ".bin") 又は GLB (out_dirn + fname + ".glb") を出力する．
data_error の場合は出力しない．形状の無いデータは出力しない (エラーではない)．
各ファイルは SafeOutputFile で作成し，必要な全てのファイルの書き込み，フラッシュ，クローズが成功した場合だけ確定する．
失敗した場合は，自分で作った一時ファイル又は新規のファイルを削除し，既存のファイルは変更しない．
glTF の確定は BIN，JSON の順で，途中で失敗した場合は先に確定した BIN は元に戻らない．
出力の処理で JSON を変更する (buffers の追加，テクスチャのパスの変換) ので，同じデータで2回以上は呼ばない (従来と同じ)．

@retval true   出力した，又は形状が無いので出力しなかった
@retval false  出力に失敗した，又は data_error
*/
bool  GLTFData::outputFile(const char* fname, const char* out_dirn, const char* tex_dirn, const char* bin_dirn)
{
    if (this->data_error) {     // ジョイントの不整合などを検出している．不完全な glTF は出力しない
        PRINT_MESG("GLTFData::outputFile: ERROR: data error has occurred. file is not output. (%s)\n", fname!=NULL ? fname : "");
        return false;
    }
    if (fname==NULL) {
        PRINT_MESG("GLTFData::outputFile: ERROR: file name is NULL.\n");
        return false;
    }
    // 形状の無いデータ（SHELL が無い，又は BIN データが空）は出力しない（G-02．以前は存在しないメッシュを参照し，
    // byteLength の不正な glTF を出力していた）．BIN データの大きさがあるのに領域が無い場合はエラーにする．
    if (this->shell_no==0 || this->bin_buffer.vldsz<=0) {
        PRINT_MESG("GLTFData::outputFile: WARNING: no geometry data. file is not output. (%s)\n", fname);
        return true;
    }
    if (this->bin_buffer.buf==NULL) {
        PRINT_MESG("GLTFData::outputFile: ERROR: binary data is lost. file is not output. (%s)\n", fname);
        this->data_error = true;
        return false;
    }

    char* packname = pack_head_tail_char(get_file_name(fname), ' ');
    if (packname==NULL) {
        PRINT_MESG("GLTFData::outputFile: ERROR: no more memory. (%s)\n", fname);
        return false;
    }
    Buffer file_name = make_Buffer_bystr(packname);
    ::free(packname);
    if (file_name.buf==NULL) {
        PRINT_MESG("GLTFData::outputFile: ERROR: no more memory. (%s)\n", fname);
        return false;
    }
    //
    canonical_filename_Buffer(&file_name, TRUE);
    if (file_name.buf[0]=='.') file_name.buf[0] = '_';
    
    //
    bool ret = false;
    if (this->glb_out) {
        ret = this->output_glb ((char*)file_name.buf, (char*)out_dirn, (char*)tex_dirn, (char*)bin_dirn);
    }
    else {
        ret = this->output_gltf((char*)file_name.buf, (char*)out_dirn, (char*)tex_dirn, (char*)bin_dirn);
    }

    free_Buffer(&file_name);
    return ret;
}


/**
bool  GLTFData::output_gltf(char* fn, char* out_dirn, char* tex_dirn, char* bin_dirn)

glTF の JSON ファイルと BIN ファイルを出力する (outputFile() から呼ぶ)．両方の書き込みが成功した場合だけ確定する．
JSON の文字列を作れない場合，ファイルの作成・書き込み・確定に失敗した場合は false．
*/
bool  GLTFData::output_gltf(char* fn, char* out_dirn, char* tex_dirn, char* bin_dirn)
{
    Buffer out_path = make_Buffer_bystr(out_dirn);
    cat_s2Buffer(fn, &out_path);
    change_file_extension_Buffer(&out_path, ".gltf");

    Buffer bin_path = make_Buffer_bystr(out_dirn);
    cat_s2Buffer(bin_dirn, &bin_path);
    cat_s2Buffer(fn, &bin_path);
    change_file_extension_Buffer(&bin_path, ".bin");

    Buffer tex_path = make_Buffer_bystr(tex_dirn);
    Buffer rel_path = make_Buffer_bystr(bin_dirn);
    cat_s2Buffer(fn, &rel_path);
    change_file_extension_Buffer(&rel_path, ".bin");
#ifdef WIN32
    replace_char(rel_path.buf, rel_path.vldsz, '\\', '/');
    replace_char(tex_path.buf, tex_path.vldsz, '\\', '/');
#endif
    if (out_path.buf==NULL || bin_path.buf==NULL || rel_path.buf==NULL) {
        PRINT_MESG("GLTFData::output_gltf: ERROR: no more memory.\n");
        free_Buffer(&tex_path);
        free_Buffer(&rel_path);
        free_Buffer(&out_path);
        free_Buffer(&bin_path);
        return false;
    }
    convertJson_TexturePath((char*)tex_path.buf);

    // update buffers
    char buf[LBUF];
    memset(buf, 0, LBUF);
    snprintf(buf, LBUF-1, JBXL_GLTF_BUFFERS_BIN, (char*)rel_path.buf, this->bin_buffer.vldsz);
    json_insert_parse(this->buffers, buf);

/*
    if (this->has_joints && this->matrix_buffer.vldsz>0) {
        Buffer base64 = encode_base64_Buffer(this->matrix_buffer);
        unsigned int len = base64.vldsz + LBUF;
        char* big_buf = (char*)malloc(len);
        memset(big_buf, 0, len);
        snprintf(big_buf, len-1, JBXL_GLTF_BUFFERS_B64, (char*)base64.buf, this->matrix_buffer.vldsz);
        json_insert_parse(this->buffers, big_buf);
        free_Buffer(&base64);
        ::free(big_buf);
    }
*/
    bool ok = true;
    SafeOutputFile json_out, bin_out;       // 確定しなかったファイルはデストラクタで削除する

    // output json data（従来の print_json(fp, json_data, JSON_INDENT_FORMAT) と同じ内容．テキストモード）
    Buffer json_buf = json_inverse_parse(this->json_data, JSON_INDENT_FORMAT);
    if (json_buf.buf==NULL) {
        PRINT_MESG("GLTFData::output_gltf: ERROR: failed to generate json data. file is not output. (%s)\n", (char*)out_path.buf);
        ok = false;
    }
    else {
        FILE* fp = json_out.open((char*)out_path.buf, true);
        if (fp!=NULL) {
            size_t len = strlen((const char*)json_buf.buf);
            if (len>0 && fwrite(json_buf.buf, 1, len, fp)!=len) ok = false;
            if (!json_out.close()) ok = false;
            if (!ok) PRINT_MESG("GLTFData::output_gltf: ERROR: Json file write Error! (%s)\n", (char*)out_path.buf);
        }
        else {
            PRINT_MESG("GLTFData::output_gltf: ERROR: Json file open Error! (%s)\n", (char*)out_path.buf);
            ok = false;
        }
    }
    free_Buffer(&json_buf);

    // output binary data（outputFile() で bin_buffer が空でないことを確認している）
    if (ok) {
        FILE* fp = bin_out.open((char*)bin_path.buf);
        if (fp!=NULL) {
            if (this->bin_buffer.buf!=NULL && this->bin_buffer.vldsz>0) {
                if (fwrite((void*)(this->bin_buffer.buf), (size_t)this->bin_buffer.vldsz, 1, fp)!=1) ok = false;
            }
            if (!bin_out.close()) ok = false;
            if (!ok) PRINT_MESG("GLTFData::output_gltf: ERROR: Binary file write Error! (%s)\n", (char*)bin_path.buf);
        }
        else {
            PRINT_MESG("GLTFData::output_gltf: ERROR: Binary file open Error! (%s)\n", (char*)bin_path.buf);
            ok = false;
        }
    }

    // 両方の書き込みが成功した場合だけ確定する (BIN，JSON の順)
    if (ok && !bin_out.commit()) {
        PRINT_MESG("GLTFData::output_gltf: ERROR: failed to replace the binary file. (%s)\n", (char*)bin_path.buf);
        ok = false;
    }
    if (ok && !json_out.commit()) {
        PRINT_MESG("GLTFData::output_gltf: ERROR: failed to replace the json file. (%s)\n", (char*)out_path.buf);
        ok = false;
    }

    free_Buffer(&tex_path);
    free_Buffer(&rel_path);
    free_Buffer(&out_path);
    free_Buffer(&bin_path);
    return ok;
}


/**
bool  GLTFData::output_glb(char* fn, char* out_dirn, char* tex_dirn, char* bin_dirn)

GLB ファイルを出力する (outputFile() から呼ぶ)．大きさの上限，テクスチャの情報の取得，JSON の生成，ファイルの書き込みに
失敗した場合は false (ファイルを確定しない)．存在しない，又は大きさが 0 か 4GB 以上の画像は従来どおり埋め込まずに uri を残す
(getGLBTextureInfo()．エラーではない)．埋め込むことにした画像を読めない場合 (開けない，読み込みの不足，確保の失敗) は，
0 で埋めた不正な GLB を出力せずに false を返す．
*/
bool  GLTFData::output_glb(char* fn, char* out_dirn, char* tex_dirn, char* bin_dirn)
{
    UNUSED(bin_dirn);

    // update buffers
    char buf[LBUF];
    memset(buf, 0, LBUF);
    snprintf(buf, LBUF-1, JBXL_GLTF_BUFFERS_BIN, "", 0);
    json_insert_parse(this->buffers, buf);

    Buffer out_path = make_Buffer_bystr(out_dirn);
    cat_s2Buffer(fn, &out_path);
    change_file_extension_Buffer(&out_path, ".glb");

    Buffer tex_path = make_Buffer_bystr(out_dirn);
    cat_s2Buffer(tex_dirn, &tex_path);

    glbFileHeader header;
    memcpy((void*)&(header.magic), (void*)JBXL_GLB_HEADER, 4);
    header.version = 2;
    header.length  = 0;

    glbTextureInfo* texture_info = getGLBTextureInfo((char*)tex_path.buf);
    if (this->data_error) {     // getGLBTextureInfo() でのメモリ確保の失敗
        PRINT_MESG("GLTFData::output_glb: ERROR: failed to get texture information. file is not output. (%s)\n", (char*)out_path.buf);
        free_Buffer(&out_path);
        free_Buffer(&tex_path);
        return false;
    }

    // サイズの確認 (1)．BIN チャンク（バイナリデータ + テクスチャ + PAD）と固定長部分が 32bit に収まること．
    // convertJson_gltf2glb() は bufferView のオフセットを uDWord で計算するので，その前に確認する．
    unsigned long long tex_total = 0;
    glbTextureInfo* chk_info = texture_info;
    while (chk_info!=NULL) {
        tex_total += (unsigned long long)chk_info->length + (unsigned long long)chk_info->pad;
        chk_info = chk_info->next;
    }
    unsigned long long bin_base = (unsigned long long)this->bin_offset;
    if (this->bin_buffer.vldsz>0 && (unsigned long long)this->bin_buffer.vldsz>bin_base) bin_base = (unsigned long long)this->bin_buffer.vldsz;
    unsigned long long min_total = (unsigned long long)sizeof(glbFileHeader) + sizeof(uDWord)*4 + bin_base + tex_total + 3;     // 3: BIN の PAD の最大値
    if (min_total>JBXL_GLB_MAX_LENGTH) {
        PRINT_MESG("GLTFData::output_glb: ERROR: glb data is too large (more than %llu bytes). file is not output. (%s)\n", min_total, (char*)out_path.buf);
        this->data_error = true;
        free_Buffer(&out_path);
        free_Buffer(&tex_path);
        freeGLBTextureInfo(texture_info);
        return false;
    }

    uDWord tex_size = convertJson_gltf2glb(texture_info);

    // 埋め込まない（ファイルが無い）画像の uri を，glb ファイルからの相対パス (tex_dirn + ファイル名) にする．
    // 埋め込んだ画像は uri を持たないので変わらない．
    Buffer rel_tex = make_Buffer_bystr(tex_dirn);
#ifdef WIN32
    replace_char(rel_tex.buf, rel_tex.vldsz, '\\', '/');
#endif
    convertJson_TexturePath((char*)rel_tex.buf);
    free_Buffer(&rel_tex);
    /**/
    DEBUG_MODE {
        glbTextureInfo* info = texture_info;
        while (info!=NULL) {
            PRINT_MESG("GLTFData::output_glb: Texture File = %s, Length = %d, Pad = %d\n",  (char*)info->fname->buf, info->length, info->pad);
            info = info->next;
        }
    }/**/

    // JSON Data
    glbDataChunk json_chunk;
    Buffer json_out   = json_inverse_parse(this->json_data, JSON_ONELINE_FORMAT);

    // サイズの確認 (2)．GLB ヘッダ + JSON チャンク + BIN チャンク（各 PAD を含む）の合計が 32bit に収まること．
    unsigned long long json_len64 = (json_out.buf!=NULL && json_out.vldsz>0) ? (unsigned long long)json_out.vldsz : 0;
    unsigned long long bin_len64  = (unsigned long long)(this->bin_buffer.vldsz>0 ? this->bin_buffer.vldsz : 0) + tex_size;
    unsigned long long glb_total  = (unsigned long long)sizeof(glbFileHeader)
                                  + sizeof(uDWord)*2 + json_len64 + (4 - json_len64%4)%4
                                  + sizeof(uDWord)*2 + bin_len64  + (4 - bin_len64%4)%4;
    if (json_len64==0 || glb_total>JBXL_GLB_MAX_LENGTH) {
        if (json_len64==0) PRINT_MESG("GLTFData::output_glb: ERROR: failed to generate json data. file is not output. (%s)\n", (char*)out_path.buf);
        else PRINT_MESG("GLTFData::output_glb: ERROR: glb data is too large (%llu bytes). file is not output. (%s)\n", glb_total, (char*)out_path.buf);
        this->data_error = true;
        free_Buffer(&out_path);
        free_Buffer(&tex_path);
        free_Buffer(&json_out);
        freeGLBTextureInfo(texture_info);
        return false;
    }

    uDWord len        = json_out.vldsz;         // + sizeof(uDWord)*2;
    uDWord pad        = (4 - len%4)%4;          // len -> pad: 0->0, 1->3, 2->2, 3->1
    json_chunk.length = len + pad;
    json_chunk.pad    = pad;
    json_chunk.data   = (uByte*)json_out.buf;
    memcpy((void*)&(json_chunk.type), (void*)JBXL_GLB_TYPE_JSON, 4);

    // BIN Data
    glbDataChunk bin_chunk;
    len = this->bin_buffer.vldsz + tex_size;    // + sizeof(uDWord)*2;
    pad = (4 - len%4)%4;
    bin_chunk.length = len + pad;
    bin_chunk.pad    = pad;
    bin_chunk.data   = (uByte*)bin_buffer.buf;
    memcpy((void*)&(bin_chunk.type), (void*)JBXL_GLB_TYPE_BIN, 4);
    // 
    header.length = sizeof(glbFileHeader) + json_chunk.length + bin_chunk.length + sizeof(uDWord)*4;

    // output
    bool ok = true;
    SafeOutputFile out;                     // 確定しなかったファイルはデストラクタで削除する
    FILE* fp = out.open((char*)out_path.buf);
    if (fp!=NULL) {
        if (fwrite((void*)(&header), sizeof(glbFileHeader), 1, fp)!=1) ok = false;
        // Json
        if (ok && fwrite((void*)(&json_chunk), sizeof(uDWord)*2, 1, fp)!=1) ok = false;
        if (ok && fwrite((void*)(json_chunk.data), json_out.vldsz, 1, fp)!=1) ok = false;
        for (uDWord i=0; i<json_chunk.pad && ok; i++) if (fwrite((void*)" ", 1, 1, fp)!=1) ok = false;
        // Bin（outputFile() で bin_buffer が空でないことを確認している．空の場合は書かない）
        if (ok && fwrite((void*)(&bin_chunk), sizeof(uDWord)*2, 1, fp)!=1) ok = false;
        if (ok && bin_chunk.data!=NULL && bin_buffer.vldsz>0) {
            if (fwrite((void*)(bin_chunk.data), (size_t)bin_buffer.vldsz, 1, fp)!=1) ok = false;
        }
        for (uDWord i=0; i<bin_chunk.pad && ok; i++) if (fwrite((void*)"\0", 1, 1, fp)!=1) ok = false;
        if (!ok) PRINT_MESG("GLTFData::output_glb: ERROR: GLB file write Error! (%s)\n",  (char*)out_path.buf);
        // Texrure（埋め込むことにした画像を読めない場合は，ヘッダに書いた長さを保てないので GLB を確定しない）
        glbTextureInfo* tex_info = texture_info;
        while (tex_info!=NULL && ok) {
            size_t got = 0;
            uByte* tex_buf = (uByte*)malloc(tex_info->length>0 ? tex_info->length : 1);
            if (tex_buf==NULL) {
                PRINT_MESG("GLTFData::output_glb: ERROR: no more memory for the texture. (%s)\n",  (char*)tex_info->fname->buf);
                ok = false;
                break;
            }
            FILE* tp = fopen((char*)tex_info->fname->buf, "rb");
            if (tp!=NULL) {
                got = fread(tex_buf, 1, tex_info->length, tp);
                fclose(tp);
                if (got!=(size_t)tex_info->length) {
                    PRINT_MESG("GLTFData::output_glb: ERROR: Texture file read Error! (%s)\n",  (char*)tex_info->fname->buf);
                    ok = false;
                }
            }
            else {
                PRINT_MESG("GLTFData::output_glb: ERROR: Texture file open Error! (%s)\n",  (char*)tex_info->fname->buf);
                ok = false;
            }
            if (ok && tex_info->length>0 && fwrite((void*)tex_buf, tex_info->length, 1, fp)!=1) ok = false;
            ::free(tex_buf);
            for (uDWord i=0; i<tex_info->pad && ok; i++) if (fwrite((void*)"\0", 1, 1, fp)!=1) ok = false;
            if (!ok && got==(size_t)tex_info->length) PRINT_MESG("GLTFData::output_glb: ERROR: GLB file write Error! (%s)\n",  (char*)out_path.buf);
            tex_info = tex_info->next;
        }
        bool cok = out.close();
        if (!cok && ok) PRINT_MESG("GLTFData::output_glb: ERROR: GLB file write Error! (%s)\n",  (char*)out_path.buf);
        ok = ok && cok;
        if (ok && !out.commit()) {
            PRINT_MESG("GLTFData::output_glb: ERROR: failed to replace the GLB file. (%s)\n",  (char*)out_path.buf);
            ok = false;
        }
        if (!ok) PRINT_MESG("GLTFData::output_glb: ERROR: GLB file is not output. (%s)\n",  (char*)out_path.buf);
    }
    else {
        PRINT_MESG("GLTFData::output_glb: ERROR: GLB file open Error! (%s)\n",  (char*)out_path.buf);
        ok = false;
    }

    free_Buffer(&out_path);
    free_Buffer(&tex_path);
    free_Buffer(&json_out);
    freeGLBTextureInfo(texture_info);
    return ok;
}


// "xyz.png"  ->  "(tex_dirn)xyz.png"
void  GLTFData::convertJson_TexturePath(char* tex_dirn)
{
    if (tex_dirn==NULL) return;

    tJson* json = this->images;
    if (json!=NULL) json = json->next;
    if (json!=NULL) {
        while (json->esis!=NULL) json = json->esis;
    }
    //
    while (json!=NULL) {     // here is {
        tJson* uri = search_key_json(json, "uri", FALSE, 1);
        if (uri!=NULL) {
            Buffer* tex = new_Buffer((int)strlen(tex_dirn) + uri->ldat.val.vldsz + 5);   // ../ + \0 + 1(予備)
            if (tex==NULL) {
                PRINT_MESG("GLTFData::convertJson_TexturePath: ERROR: no more memory.\n");
                return;
            }
            cat_s2Buffer("\"", tex); 
            ////if (this->phantom_out && this->engine==JBXL_3D_ENGINE_UNITY) cat_s2Buffer("../", tex); 
            cat_s2Buffer(tex_dirn, tex);
            cat_s2Buffer(&(uri->ldat.val.buf[1]), tex); 
            free_Buffer(&uri->ldat.val);
            uri->ldat.val = *tex;
            ::free(tex);            // 中身は uri に移したので，new_Buffer() が確保した構造体だけを解放する
        }
        json = json->ysis;
    }
    return;
}



//////////////////////////////////////////////////////////////////////////////////////////

// Affine 

gltfFacetMinMax  GLTFData::getFacetMinMax(MeshFacetNode* facet)
{
    gltfFacetMinMax min_max;

    //min_max.index_max = facet->data_index[0];
    //min_max.index_min = facet->data_index[0];
    min_max.vertex_x_max = (float)facet->vertex_value[0].x;
    min_max.vertex_x_min = (float)facet->vertex_value[0].x;
    min_max.vertex_y_max = (float)facet->vertex_value[0].y;
    min_max.vertex_y_min = (float)facet->vertex_value[0].y;
    min_max.vertex_z_max = (float)facet->vertex_value[0].z;
    min_max.vertex_z_min = (float)facet->vertex_value[0].z;
/*
    min_max.normal_x_max = (float)facet->normal_value[0].x;
    min_max.normal_x_min = (float)facet->normal_value[0].x;
    min_max.normal_y_max = (float)facet->normal_value[0].y;
    min_max.normal_y_min = (float)facet->normal_value[0].y;
    min_max.normal_z_max = (float)facet->normal_value[0].z;
    min_max.normal_z_min = (float)facet->normal_value[0].z;
    min_max.texcrd_u_max = (float)facet->texcrd_value[0].u;
    min_max.texcrd_u_min = (float)facet->texcrd_value[0].u;
    min_max.texcrd_v_max = 1.0f - (float)facet->texcrd_value[0].v;
    min_max.texcrd_v_min = 1.0f - (float)facet->texcrd_value[0].v;

    for (int i=1; i<facet->num_index; i++) {
        i_temp = facet->data_index[i];
        if (min_max.index_max < i_temp) min_max.index_max = i_temp;
        if (min_max.index_min > i_temp) min_max.index_min = i_temp;
    }
*/

    float  f_temp;
    for (int i=1; i<facet->num_vertex; i++) {
        f_temp = (float)facet->vertex_value[i].x;
        if (min_max.vertex_x_max < f_temp) min_max.vertex_x_max = f_temp;
        if (min_max.vertex_x_min > f_temp) min_max.vertex_x_min = f_temp;
        f_temp = (float)facet->vertex_value[i].y;
        if (min_max.vertex_y_max < f_temp) min_max.vertex_y_max = f_temp;
        if (min_max.vertex_y_min > f_temp) min_max.vertex_y_min = f_temp;
        f_temp = (float)facet->vertex_value[i].z;
        if (min_max.vertex_z_max < f_temp) min_max.vertex_z_max = f_temp;
        if (min_max.vertex_z_min > f_temp) min_max.vertex_z_min = f_temp;
/*
        f_temp = (float)facet->normal_value[i].x;
        if (min_max.normal_x_max < f_temp) min_max.normal_x_max = f_temp;
        if (min_max.normal_x_min > f_temp) min_max.normal_x_min = f_temp;
        f_temp = (float)facet->normal_value[i].y;
        if (min_max.normal_y_max < f_temp) min_max.normal_y_max = f_temp;
        if (min_max.normal_y_min > f_temp) min_max.normal_y_min = f_temp;
        f_temp = (float)facet->normal_value[i].z;
        if (min_max.normal_z_max < f_temp) min_max.normal_z_max = f_temp;
        if (min_max.normal_z_min > f_temp) min_max.normal_z_min = f_temp;

        f_temp = (float)facet->texcrd_value[i].u;
        if (min_max.texcrd_u_max < f_temp) min_max.texcrd_u_max = f_temp;
        if (min_max.texcrd_u_min > f_temp) min_max.texcrd_u_min = f_temp;
        f_temp = 1.0f - (float)facet->texcrd_value[i].v;
        if (min_max.texcrd_v_max < f_temp) min_max.texcrd_v_max = f_temp;
        if (min_max.texcrd_v_min > f_temp) min_max.texcrd_v_min = f_temp;
*/
    }

    return min_max;
}



///////////////////////////////////////////////////////////////////////////////////////////////////
// GLB
//

/**
uDWord  GLTFData::convertJson_gltf2glb(glbTextureInfo* tex_info)

glTFの Jsonデータを glbの Jsonデータに変換する．

@param   tex_info  テクスチャ情報を格納したデータへのポインタ
@retval  テクスチャデータの合計サイズ．PADを含む．uDWord（unsigned 4Byte int）
*/
uDWord  GLTFData::convertJson_gltf2glb(glbTextureInfo* tex_info)
{
    char buf[LBUF];

    uDWord tex_size = 0;
    while (tex_info!=NULL) {
        // bufferViews
        memset(buf, 0, LBUF);
        uDWord length = tex_info->length + tex_info->pad;
        snprintf(buf, LBUF-1, JBXL_GLTF_VIEWS_DATA, 0, this->bin_offset, length);
        json_insert_parse(this->buffviews, buf);
        // images: 画像オブジェクトの uri をその場で bufferView と mimeType に置き換える．
        // 埋め込まない（ファイルが無い）画像は uri のまま残るので，配列の順番（textures の source）を変えないようにその場で置き換える．
        tJson* image_obj = tex_info->json->prev;
        del_json(&(tex_info->json));
        memset(buf, 0, LBUF);
        snprintf(buf, LBUF-1, JBXL_GLB_ACCESSORS_PNG_IMAGE, this->view_no);
        json_insert_parse(image_obj, buf);
        //
        this->bin_offset += length;
        this->view_no++;
        this->accessor_no++;
        tex_size = tex_size + length;
        tex_info = tex_info->next;
    }

    // buffers
    uDWord bin_len = this->bin_buffer.vldsz + tex_size;
    uDWord bin_pad = (4 - bin_len%4)%4;

    tJson* buffer_uri = search_key_json(this->buffers, "uri", FALSE, 1);
    tJson* buffer_len = buffer_uri->ysis;
    del_json(&buffer_uri);
    json_set_uint_val(buffer_len, bin_len + bin_pad);     // 2GiB 以上でも負の数にならないように符号無しで設定する（合計は output_glb() で 32bit 以内を確認済み）

    return tex_size;
}


glbTextureInfo*  GLTFData::getGLBTextureInfo(const char* tex_dirn)
{
    // Search Texture Top
    tJson* tjsn = this->images;
    if (tjsn!=NULL) tjsn = tjsn->next;
    if (tjsn!=NULL) {
        while (tjsn->esis!=NULL) tjsn = tjsn->esis;
    }

    // Texture Data
    glbTextureInfo*  p_tex_info = NULL;
    glbTextureInfo** n_info = &p_tex_info;
    //
    while (tjsn!=NULL) {     // here is {
        tJson* texture_uri = search_key_json(tjsn, "uri", FALSE, 1);
        if (texture_uri!=NULL && texture_uri->ldat.val.buf!=NULL) {
            // メモリ確保に失敗した場合は，作成済みのリストを解放し，data_error を設定して NULL を返す（呼び出し側は glb を出力しない）
            *n_info = (glbTextureInfo*)malloc(sizeof(glbTextureInfo));
            if (*n_info==NULL) {
                PRINT_MESG("GLTFData::getGLBTextureInfo: ERROR: no more memory!\n");
                freeGLBTextureInfo(p_tex_info);
                this->data_error = true;
                return NULL;
            }
            (*n_info)->length = 0;
            (*n_info)->pad    = 0;
            (*n_info)->fname  = new_Buffer((int)strlen(tex_dirn) + texture_uri->ldat.val.vldsz + 2);     // \0 + 1(予備)
            (*n_info)->json   = texture_uri;
            (*n_info)->next   = NULL;
            if ((*n_info)->fname==NULL || (*n_info)->fname->buf==NULL) {     // Buffer 構造体と内部バッファの両方を確認する
                PRINT_MESG("GLTFData::getGLBTextureInfo: ERROR: no more memory!\n");
                del_Buffer(&((*n_info)->fname));
                ::free(*n_info);
                *n_info = NULL;
                freeGLBTextureInfo(p_tex_info);
                this->data_error = true;
                return NULL;
            }
            //
            cat_s2Buffer(tex_dirn, (*n_info)->fname);
            if (texture_uri->ldat.val.buf[0]=='"') {                                                // 最初の " を避ける
                cat_s2Buffer(&(texture_uri->ldat.val.buf[1]), (*n_info)->fname);
            }
            if ((*n_info)->fname->buf[(*n_info)->fname->vldsz-1]=='"') {                            // 最期の " を避ける
                (*n_info)->fname->buf[(*n_info)->fname->vldsz-1] = '\0';
                (*n_info)->fname->vldsz--;
            }
            //
            // 存在しない（file_size() は負の値を返す）か，大きさが 0 または 4GB 以上のファイルは glb に埋め込まない（uri のまま残す）．
            // 長さは uDWord なので，負の値をそのまま使うとヘッダに約 4GB と書き，その長さを出力してしまう．
            unsigned long int fsz = file_size((char*)(*n_info)->fname->buf);
            if (fsz==0 || fsz>(unsigned long int)0xfffffff0UL) {
                PRINT_MESG("GLTFData::getGLBTextureInfo: WARNING: texture file is not found or invalid. not embedded. (%s)\n", (char*)(*n_info)->fname->buf);
                del_Buffer(&((*n_info)->fname));
                ::free(*n_info);
                *n_info = NULL;
            }
            else {
                uDWord len = (uDWord)fsz;
                (*n_info)->length = len;
                (*n_info)->pad    = (4 - len%4)%4;
                //
                n_info = &((*n_info)->next);
            }
        }
        tjsn = tjsn->ysis;
    }
    
    /*
    glbTextureInfo* info = p_tex_info;
    while (info!=NULL) {
        print_message("======> %s %d %d\n",  (char*)info->fname->buf, info->length, info->pad);
        info = info->next;
    }
    */
    return p_tex_info;
}


void  GLTFData::freeGLBTextureInfo(glbTextureInfo* texture_info)
{
    glbTextureInfo* tinfo = texture_info;
    while (tinfo!=NULL) {
        glbTextureInfo* next = tinfo->next;
        del_Buffer(&(tinfo->fname));
        ::free(tinfo);
        tinfo = next;
    }
    return;
}

