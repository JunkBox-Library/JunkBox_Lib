/**
@brief    メッシュデータを Wavefront OBJ (.obj) とマテリアル (.mtl) のファイルに出力するクラス OBJData の実装
@file     OBJDataTool.cpp
@author   Fumi.Iseki (C)
*/

#include  "OBJDataTool.h"

#include  <cfloat>
#include  <cmath>


using namespace jbxl;


///////////////////////////////////////////////////////////////////////////////////////////////////
//

void  OBJData::init(int n)
{
    this->obj_name    = init_Buffer();
    this->num_obj     = n;
    this->phantom_out = true;
    this->no_offset   = false;

    this->forUnity    = true;
    this->forUE       = false;

    this->engine      = JBXL_3D_ENGINE_UE;
    this->next        = NULL;
    this->geo_node    = NULL;
    this->mtl_node    = NULL;
    this->affineTrans = NULL;
}


void  OBJData::free(void)
{
    free_Buffer(&(this->obj_name));

    this->delAffineTrans();
    this->affineTrans = NULL;

    delete(this->geo_node);
    delete(this->mtl_node);
    this->geo_node = NULL;
    this->mtl_node = NULL;

    this->delete_next();
}


void  OBJData::setEngine(int e)
{
    this->setUnity(false);
    this->setUE(false);
    //
    this->engine = e;
    if (e == JBXL_3D_ENGINE_UNITY)   this->setUnity(true);
    else if (e == JBXL_3D_ENGINE_UE) this->setUE(true);

    return;
}


void  OBJData::delete_next(void)
{
    if (this->next==NULL) return;

    OBJData* _next = this->next;
    while (_next!=NULL) {
        OBJData* _curr_node = _next;
        _next = _next->next;
        _curr_node->next = NULL;
        delete(_curr_node);
    }
    this->next = NULL;
}


/**
SHELL を新しい OBJData としてリストの最後に追加する．

@param  shelldata  SHELL のデータ．所有権は移らない．NULL なら何もしない
@param  collider   コライダーを付けるか
*/
void  OBJData::addShell(MeshObjectData* shelldata, bool collider)
{
    if (shelldata==NULL) return;

    OBJData* ptr_obj = this;
    while (ptr_obj->next!=NULL) ptr_obj = ptr_obj->next;
    //
    ptr_obj->next = new OBJData(-1);
    this->num_obj++;

    if (shelldata->affineTrans!=NULL) {
        if (this->affineTrans==NULL) {
            this->affineTrans = new AffineTrans<double>();
            this->setAffineTrans(*(shelldata->affineTrans));
        }
        ptr_obj->next->setAffineTrans(*(shelldata->affineTrans));
    }
    ptr_obj->next->obj_name = dup_Buffer(shelldata->data_name);

    MeshFacetNode* facet = shelldata->facet;
    OBJFacetGeoNode** _geo_node = &(ptr_obj->next->geo_node);
    OBJFacetMtlNode** _mtl_node = &(ptr_obj->next->mtl_node);
    while (facet!=NULL) {
        if (facet->num_vertex != facet->num_texcrd) {
            PRINT_MESG("OBJData::addShell: Error: missmatch vertex and uvmap number! (%d != %d)\n", facet->num_vertex, facet->num_texcrd);
            facet = facet->next;
            continue;
        }

        // UV Map and PLANAR Texture
        if (facet->material_param.mapping==MATERIAL_MAPPING_PLANAR) {
            Vector<double> scale(1.0, 1.0, 1.0);
            if (shelldata->affineTrans!=NULL) scale = shelldata->affineTrans->getScale();
            facet->generatePlanarUVMap(scale, facet->texcrd_value);
        }
        facet->execAffineTransUVMap(facet->texcrd_value, facet->num_vertex);

        // Geometory
        *_geo_node = new OBJFacetGeoNode();
        *_mtl_node = new OBJFacetMtlNode();
        (*_geo_node)->num_index = facet->num_index;
        (*_geo_node)->data_index = (int*)malloc(sizeof(int)*(*_geo_node)->num_index);
        if ((*_geo_node)->data_index != NULL) {
            for (int i = 0; i < (*_geo_node)->num_index; i++) {
                (*_geo_node)->data_index[i] = facet->data_index[i];
            }
        }
        else {
            (*_geo_node)->num_index = 0;        // 空のノードにして出力時に参照しないようにする
            return;
        }

        (*_geo_node)->collider = collider;
        (*_geo_node)->num_vertex = facet->num_vertex;
        (*_geo_node)->vv = newArray<Vector<double> >((*_geo_node)->num_vertex);
        (*_geo_node)->vn = newArray<Vector<double> >((*_geo_node)->num_vertex);
        (*_geo_node)->vt = newArray<UVMap<double> >((*_geo_node)->num_vertex);
        if ((*_geo_node)->vv != NULL && (*_geo_node)->vn != NULL && (*_geo_node)->vt != NULL) {
            for (int i = 0; i < (*_geo_node)->num_vertex; i++) {
                (*_geo_node)->vv[i] = facet->vertex_value[i];
                (*_geo_node)->vn[i] = facet->normal_value[i];
                (*_geo_node)->vt[i] = facet->texcrd_value[i];
            }
        }
        else {
            deleteArrayNull((*_geo_node)->vv);
            deleteArrayNull((*_geo_node)->vn);
            deleteArrayNull((*_geo_node)->vt);
            freeNull((*_geo_node)->data_index);
            (*_geo_node)->num_index  = 0;       // 空のノードにして出力時に参照しないようにする
            (*_geo_node)->num_vertex = 0;
            return;
        }

        // Material
        (*_geo_node)->material = dup_Buffer(facet->material_id);
        (*_mtl_node)->material = dup_Buffer(facet->material_id);
        (*_mtl_node)->same_material = facet->same_material;
        if (!(*_mtl_node)->same_material) {
            (*_mtl_node)->material_param.dup(facet->material_param);
            (*_mtl_node)->setup_params();
        }

        _geo_node = &((*_geo_node)->next);
        _mtl_node = &((*_mtl_node)->next);
        facet = facet->next;
    }
}


/**
static bool  _obj_normal_trans(AffineTrans<double>* affine, const Vector<double>& cof, Vector<double>& vn)

法線を変換して正規化する（FBXDataTool と同じ方法）．線形部分 A = R*S に対して R*cof を作用させる．
cof は S の余因子 diag(sy*sz, sx*sz, sx*sy) に det(S) の符号を掛け，最大成分の絶対値で割ったもの．S が正則なら
S^-1 の正の定数倍なので，法線の正しい変換 A^-T と同じ向きになり，拡大縮小率に 0 があっても定義できる．
det(S)<0（鏡映）の場合は，execAffineTrans() で三角形の頂点の順番を逆にして，面の向きと法線を一致させる．

@retval true  変換した法線 (長さ 1)
@retval false 有効な法線が得られない (vn は (0,0,0))
*/
static bool  _obj_normal_trans(AffineTrans<double>* affine, const Vector<double>& cof, Vector<double>& vn)
{
    double len0 = sqrt(vn.x*vn.x + vn.y*vn.y + vn.z*vn.z);
    if (affine!=NULL) {
        vn.x *= cof.x;
        vn.y *= cof.y;
        vn.z *= cof.z;
        vn = affine->execRotation(vn);
    }
    double len = sqrt(vn.x*vn.x + vn.y*vn.y + vn.z*vn.z);
    if (std::isfinite(len0) && std::isfinite(len) && len0>Zero_Eps && len>Zero_Eps*len0) {
        vn = vn/len;
        return true;
    }
    vn = Vector<double>(0.0, 0.0, 0.0);
    return false;
}


/**
Vector<double>  OBJData::execAffineTrans(void)

アフィン変換を行う．

no_offset が trueの場合，データの中心を原点に戻し，実際の位置をオフセットで返す．

<ul>
<li>法線は _obj_normal_trans() で変換する（平行移動は適用しない）．
  鏡映 (det(S)<0) の場合は三角形の頂点の順番を逆にする（glTF の読み込み側と同じく，面の表を法線の側にする）．</li>
<li>有効な法線が無い頂点は，その頂点を含む最初の退化していない三角形の面の法線にする．それも無い場合は (0,0,1)（FBX と同じ）．</li>
</ul>

@retval データのオフセット．
*/
Vector<double>  OBJData::execAffineTrans(void)
{
    Vector<double> center(0.0, 0.0, 0.0);

    OBJData* obj = this->next;  // Top はアンカー
    if (obj!=NULL && no_offset) {
        if (obj->affineTrans!=NULL) center = obj->affineTrans->getShift();
    }

    while (obj!=NULL) {
        AffineTrans<double>* affine = obj->affineTrans;
        Vector<double> cof(1.0, 1.0, 1.0);          // 拡大縮小の余因子 (sy*sz, sx*sz, sx*sy) x sign(det(S)) を最大成分の絶対値で割ったもの
        bool mirror = false;
        if (affine!=NULL) {
            Vector<double> sc = affine->getScale();
            cof.set(sc.y*sc.z, sc.x*sc.z, sc.x*sc.y);
            double m = fabs(cof.x);
            if (fabs(cof.y)>m) m = fabs(cof.y);
            if (fabs(cof.z)>m) m = fabs(cof.z);
            if (std::isfinite(m) && m>0.0 && std::isfinite(cof.x) && std::isfinite(cof.y) && std::isfinite(cof.z)) {
                int neg = (sc.x<0.0) + (sc.y<0.0) + (sc.z<0.0);
                if (neg%2==1 && sc.x!=0.0 && sc.y!=0.0 && sc.z!=0.0) { mirror = true; m = -m;}
                cof = cof/m;
            }
            else cof.set(0.0, 0.0, 0.0);
        }
        OBJFacetGeoNode* facet = obj->geo_node;
        while(facet!=NULL) {
            for (int i=0; i<facet->num_vertex; i++) {
                if (affine!=NULL) facet->vv[i] = affine->execTrans(facet->vv[i]);     // 頂点座標
                facet->vv[i] = facet->vv[i] - center;      // 変換の無い SHELL も中心を原点に戻す
                Vector<double> vn = facet->vn[i];           // 法線ベクトル（以前は回転だけだったので，拡大縮小が等方でない SHELL の法線が傾いていた）
                _obj_normal_trans(affine, cof, vn);         // 無効な法線は (0,0,0) になる
                facet->vn[i] = vn;
            }
            if (mirror && facet->data_index!=NULL) {
                for (int i=0; i+2<facet->num_index; i+=3) { int t = facet->data_index[i+1]; facet->data_index[i+1] = facet->data_index[i+2]; facet->data_index[i+2] = t;}
            }
            // 有効な法線が無い頂点は面の法線にする．それも無い場合は (0,0,1)（FillZeroNormals()．FBX と同じ規則）
            if (facet->vn!=NULL) {
                FillZeroNormals(facet->vv, facet->vn, facet->num_vertex, facet->data_index, facet->num_index);
            }
            facet = facet->next;
        }
        obj = obj->next;
    }

    return center;
}


/// 全てのファイルを確定する．途中で失敗した場合は false（先に確定したファイルは元に戻らない）
static bool  _obj_commit_files(std::list<SafeOutputFile>& files)
{
    for (std::list<SafeOutputFile>::iterator it=files.begin(); it!=files.end(); it++) {
        if (!it->commit()) {
            PRINT_MESG("OBJData: ERROR: failed to replace the file %s\n", it->get_path());
            return false;
        }
    }
    return true;
}


/// 出力できる値か．NaN と Inf は正常なメッシュとして扱えないので出力しない．有限で FLT_MAX を超える値の float への
/// キャストは未定義動作になるので出力しない
static bool  _obj_float(double v)
{
    return std::isfinite(v) && fabs(v)<=(double)FLT_MAX;
}


/// float に変換した値 v を，有効桁数 9 (元の float に戻せる) の文字列 (snprint_real()．小数点はロケールに依らず '.') にして buf に書く．
/// buf の大きさは LEN_REAL*2 以上．v は _obj_float() で確認済みであること (有限で float の範囲内．この場合は通常失敗しない)．
/// 失敗した場合は ok を false にする (buf は "nan"．呼出し側は ok を確認して，その出力を失敗にする (ファイルを確定しない))
static const char*  _obj_real(char* buf, double v, bool& ok)
{
    if (snprint_real(buf, LEN_REAL*2, (double)(float)v, 9)<0) {
        strcpy(buf, "nan");
        ok = false;
    }
    return buf;
}


/// UE 用の頂点の座標 (float にしてから 100 倍して出力する) が有限か．_obj_float() を満たす値について調べる
static bool  _obj_float_ue(double v)
{
    return std::isfinite((float)v*100.f);
}


//void  OBJData::outputFile(const char* fname, const char* out_dirn, const char* ptm_dirn, const char* tex_dirn, const char* mtl_dirn)
/**
bool  OBJData::outputFile(const char* fname, const char* out_dirn, const char* tex_dirn, const char* mtl_dirn)

OBJ ファイル (out_dirn + 正規化した fname + ".obj"．Unity 用に分割した場合は "_1.obj" 等も) と，MTL ファイル
(out_dirn + mtl_dirn + fname + ".mtl") を出力する．
各ファイルは SafeOutputFile で作成し，全てのファイルの書き込み，フラッシュ，クローズが成功した場合だけ確定する (MTL，OBJ の順)．
どれかが失敗した場合は，自分で作った一時ファイル又は新規のファイルを削除し，既存のファイルは変更しない．
確定の途中で失敗した場合は，先に確定したファイルは元に戻らない (複数のファイルを原子的には置き換えない)．

@param  fname     ファイル名
@param  out_dirn  出力するディレクトリ
@param  tex_dirn  テクスチャのディレクトリ
@param  mtl_dirn  MTL ファイルのディレクトリ（out_dirn からの相対パス）
@retval true   全てのファイルを出力した
@retval false  出力に失敗した
*/
bool  OBJData::outputFile(const char* fname, const char* out_dirn, const char* tex_dirn, const char* mtl_dirn)
{
    if (fname==NULL) {
        PRINT_MESG("OBJData::outputFile: ERROR: file name is NULL.\n");
        return false;
    }
    char* packname = pack_head_tail_char(get_file_name(fname), ' ');
    if (packname==NULL) {
        PRINT_MESG("OBJData::outputFile: ERROR: no more memory. (%s)\n", fname);
        return false;
    }
    Buffer file_name = make_Buffer_bystr(packname);
    ::free(packname);
    if (file_name.buf==NULL) {
        PRINT_MESG("OBJData::outputFile: ERROR: no more memory. (%s)\n", fname);
        return false;
    }
    //
    canonical_filename_Buffer(&file_name, TRUE);
    if (file_name.buf[0]=='.') file_name.buf[0] = '_';

    //this->output_mtl((char*)file_name.buf, (char*)out_dirn, (char*)ptm_dirn, (char*)tex_dirn, (char*)mtl_dirn);
    //this->output_obj((char*)file_name.buf, (char*)out_dirn, (char*)ptm_dirn, (char*)tex_dirn, (char*)mtl_dirn);
    bool ret = false;
    try {
        std::list<SafeOutputFile> files;        // 確定しなかったファイルはデストラクタで削除する
        ret = this->prepare_mtl(files, (char*)file_name.buf, (char*)out_dirn, (char*)tex_dirn, (char*)mtl_dirn) &&
              this->prepare_obj(files, (char*)file_name.buf, (char*)out_dirn, (char*)tex_dirn, (char*)mtl_dirn) &&
              _obj_commit_files(files);
    }
    catch (std::bad_alloc&) {
        PRINT_MESG("OBJData::outputFile: ERROR: no more memory. (%s)\n", fname);
        ret = false;
    }
    if (!ret) PRINT_MESG("OBJData::outputFile: ERROR: failed to output the OBJ/MTL files. (%s)\n", (char*)file_name.buf);
    //
    free_Buffer(&file_name);
    return ret;
}


//void  OBJData::output_mtl(char* fname, char* out_dirn, char* ptm_dirn, char* tex_dirn, char* mtl_dirn)
/**
bool  OBJData::output_mtl(char* fname, char* out_dirn, char* tex_dirn, char* mtl_dirn)

MTL ファイルだけを出力する．ファイルの作成と確定は outputFile() と同じ．失敗した場合は false．

@param  fname     ファイル名
@param  out_dirn  出力するディレクトリ
@param  tex_dirn  テクスチャのディレクトリ
@param  mtl_dirn  MTL ファイルのディレクトリ（out_dirn からの相対パス）
@retval true   出力した
@retval false  失敗した
*/
bool  OBJData::output_mtl(char* fname, char* out_dirn, char* tex_dirn, char* mtl_dirn)
{
    try {
        std::list<SafeOutputFile> files;
        return this->prepare_mtl(files, fname, out_dirn, tex_dirn, mtl_dirn) && _obj_commit_files(files);
    }
    catch (std::bad_alloc&) {
        PRINT_MESG("OBJData::output_mtl: ERROR: no more memory.\n");
    }
    return false;
}


//void  OBJData::output_obj(char* fname, char* out_dirn, char* ptm_dirn, char* tex_dirn, char* mtl_dirn)
/**
bool  OBJData::output_obj(char* fname, char* out_dirn, char* tex_dirn, char* mtl_dirn)

OBJ ファイル (Unity 用に分割した場合は全て) だけを出力する．ファイルの作成と確定は outputFile() と同じ．失敗した場合は false．

@param  fname     ファイル名
@param  out_dirn  出力するディレクトリ
@param  tex_dirn  テクスチャのディレクトリ
@param  mtl_dirn  MTL ファイルのディレクトリ（out_dirn からの相対パス）
@retval true   出力した
@retval false  失敗した
*/
bool  OBJData::output_obj(char* fname, char* out_dirn, char* tex_dirn, char* mtl_dirn)
{
    try {
        std::list<SafeOutputFile> files;
        return this->prepare_obj(files, fname, out_dirn, tex_dirn, mtl_dirn) && _obj_commit_files(files);
    }
    catch (std::bad_alloc&) {
        PRINT_MESG("OBJData::output_obj: ERROR: no more memory.\n");
    }
    return false;
}


/*
bool  OBJData::prepare_mtl(std::list<SafeOutputFile>& files, char* fname, char* out_dirn, char* tex_dirn, char* mtl_dirn)

MTL ファイルを作成して書き込み，閉じる (確定はしない)．内容は従来の output_mtl() と同じ．
std::bad_alloc を投げる場合がある (files の要素の追加)．
*/
bool  OBJData::prepare_mtl(std::list<SafeOutputFile>& files, char* fname, char* out_dirn, char* tex_dirn, char* mtl_dirn)
{
    if (fname==NULL) return false;
    Buffer mtl_path = make_Buffer_bystr(out_dirn);
    //if (phantom_out && ptm_dirn!=NULL) cat_s2Buffer(ptm_dirn, &mtl_path);
    cat_s2Buffer(mtl_dirn, &mtl_path);
    cat_s2Buffer(fname,    &mtl_path);
    change_file_extension_Buffer(&mtl_path, ".mtl");
    if (mtl_path.buf==NULL) {
        PRINT_MESG("OBJData::output_mtl: ERROR: no more memory.\n");
        return false;
    }

    files.emplace_back();
    SafeOutputFile& out = files.back();
    FILE* fp = out.open((char*)mtl_path.buf);
    if (fp==NULL) {
        PRINT_MESG("OBJData::output_mtl: ERROR: Material file open Error! (%s)\n", (char*)mtl_path.buf);
        free_Buffer(&mtl_path);
        return false;
    }

    fprintf(fp, "# %s\n", OBJDATATOOL_STR_MTLFL);
    fprintf(fp, "# %s\n", OBJDATATOOL_STR_TOOL);
    fprintf(fp, "# %s\n", OBJDATATOOL_STR_AUTHOR);
    fprintf(fp, "# %s\n", OBJDATATOOL_STR_VER);

    Buffer tex_path = make_Buffer_bystr(tex_dirn!=NULL ? tex_dirn : "");
#ifdef WIN32
    replace_char(tex_path.buf, tex_path.vldsz, '\\', '/');        // for MS Windows
#endif

    bool ok = true;
    tList* material_list = NULL;
    OBJData* obj = this->next;
    while (obj!=NULL && ok) {
        OBJFacetMtlNode* node = obj->mtl_node;
        while(node!=NULL) {
            if (!node->same_material && node->material.buf!=NULL) {
                // check material
                tList* mat = search_key_tList(material_list, (char*)node->material.buf, 1);
                if (mat==NULL) {
                    tList* lt = add_tList_node_str(material_list, node->material.buf, NULL);
                    if (lt==NULL) {
                        PRINT_MESG("OBJData::output_mtl: ERROR: no more memory.\n");
                        ok = false;
                        break;
                    }
                    if (material_list==NULL) material_list = lt;

                    // outpust
                    fprintf(fp, "#\n");
                    fprintf(fp, "newmtl %s\n", node->material.buf+1);                   // マテリアル名

                    if (node->map_kd.buf!=NULL) {
                        fprintf(fp, "map_Kd %s%s\n", (char*)tex_path.buf, node->map_kd.buf);       // Texture ファイル名
                    }
                    if (node->map_ks.buf!=NULL) {
                        fprintf(fp, "map_Ks %s%s\n", (char*)tex_path.buf, node->map_ks.buf);       // Specular Map ファイル名
                    }
                    if (node->map_bump.buf!=NULL) {
                        fprintf(fp, "map_bump %s%s\n", (char*)tex_path.buf, node->map_bump.buf);   // Bump Map ファイル名
                    }

                    double vals[11] = { node->ka.x, node->ka.y, node->ka.z, node->kd.x, node->kd.y, node->kd.z,
                                        node->ks.x, node->ks.y, node->ks.z, node->dd, node->ni };
                    for (int i=0; i<11; i++) {
                        if (!_obj_float(vals[i])) {
                            PRINT_MESG("OBJData::output_mtl: ERROR: material value is not finite or out of float range. (%s)\n", (char*)mtl_path.buf);
                            ok = false;
                        }
                    }
                    if (!ok) break;
                    // マテリアルの値は従来どおり float の値を出力する．書式は _obj_real() (小数点はロケールに依らず '.')
                    char n1[LEN_REAL*2], n2[LEN_REAL*2], n3[LEN_REAL*2];
                    bool nok = true;
                    fprintf(fp, "Ka %s %s %s\n", _obj_real(n1, node->ka.x, nok), _obj_real(n2, node->ka.y, nok), _obj_real(n3, node->ka.z, nok));
                    fprintf(fp, "Kd %s %s %s\n", _obj_real(n1, node->kd.x, nok), _obj_real(n2, node->kd.y, nok), _obj_real(n3, node->kd.z, nok));
                    fprintf(fp, "Ks %s %s %s\n", _obj_real(n1, node->ks.x, nok), _obj_real(n2, node->ks.y, nok), _obj_real(n3, node->ks.z, nok));

                    fprintf(fp, "d %s\n",  _obj_real(n1, node->dd, nok));
                    fprintf(fp, "Ni %s\n", _obj_real(n1, node->ni, nok));
                    if (!nok) {     // 数値の書式化に失敗した (ファイルを確定しない)
                        PRINT_MESG("OBJData::output_mtl: ERROR: failed to format a material value. (%s)\n", (char*)mtl_path.buf);
                        ok = false;
                        break;
                    }

                    fprintf(fp, "illum %d\n", node->illum);
                }
            }
            node = node->next;
        }
        obj = obj->next;
    }
    del_tList(&material_list);

    if (!out.close()) ok = false;
    if (!ok) PRINT_MESG("OBJData::output_mtl: ERROR: Material file write Error! (%s)\n", (char*)mtl_path.buf);
    free_Buffer(&mtl_path);
    free_Buffer(&tex_path);
    return ok;
}


/*
bool  OBJData::prepare_obj(std::list<SafeOutputFile>& files, char* fname, char* out_dirn, char* tex_dirn, char* mtl_dirn)

OBJ ファイル (Unity 用に分割する場合は全て) を作成して書き込み，閉じる (確定はしない)．内容は従来の output_obj() と同じ．
std::bad_alloc を投げる場合がある (files の要素の追加)．
*/
bool  OBJData::prepare_obj(std::list<SafeOutputFile>& files, char* fname, char* out_dirn, char* tex_dirn, char* mtl_dirn)
{
    UNUSED(tex_dirn);
//PRINT_MESG("===> %s, %s, %s, %s, %s, %s\n", fname, out_dirn, ptm_dirn, tex_dirn, mtl_dirn);
    if (fname==NULL) return false;

    Buffer obj_path = make_Buffer_bystr((char*)out_dirn);
    //if (phantom_out && ptm_dirn!=NULL) cat_s2Buffer(ptm_dirn, &obj_path);
    cat_s2Buffer(fname, &obj_path);
    change_file_extension_Buffer(&obj_path, ".obj");

    Buffer mtl_path = make_Buffer_bystr(mtl_dirn);
    cat_s2Buffer(fname, &mtl_path);
    change_file_extension_Buffer(&mtl_path, ".mtl");
#ifdef WIN32
    replace_char(mtl_path.buf, mtl_path.vldsz, '\\', '/');        // for MS Windows
#endif
    if (obj_path.buf==NULL || mtl_path.buf==NULL) {
        PRINT_MESG("OBJData::output_obj: ERROR: no more memory.\n");
        free_Buffer(&obj_path);
        free_Buffer(&mtl_path);
        return false;
    }

    //
    files.emplace_back();
    SafeOutputFile* out = &files.back();
    FILE* fp = out->open((char*)obj_path.buf);
    if (fp==NULL) {
        PRINT_MESG("OBJData::output_obj: ERROR: Object file open Error! (%s)\n", (char*)obj_path.buf);
        free_Buffer(&obj_path);
        free_Buffer(&mtl_path);
        return false;
    }

    fprintf(fp, "# %s\n", OBJDATATOOL_STR_OBJFL);
    fprintf(fp, "# %s\n", OBJDATATOOL_STR_TOOL);
    fprintf(fp, "# %s\n", OBJDATATOOL_STR_AUTHOR);
    fprintf(fp, "# %s\n", OBJDATATOOL_STR_VER);

    int facet_num = 0;
    int file_num  = 1;

    bool ok = true;
    int p_num = 1;
    OBJData* obj = this->next;
    while (obj!=NULL && ok) {
        // file division for Unity
        if (facet_num>OBJDATATOOL_MAX_FACET && this->engine==JBXL_3D_ENGINE_UNITY) {
            if (!out->close()) {
                PRINT_MESG("OBJData::output_obj: ERROR: Object file write Error! (%s)\n", out->get_path());
                ok = false;
                break;
            }
            Buffer obj_file = dup_Buffer(obj_path);
            del_file_extension_Buffer(&obj_file);
            cat_s2Buffer("_", &obj_file);
            cat_s2Buffer(itostr(file_num), &obj_file);
            cat_s2Buffer(".obj", &obj_file);

            files.emplace_back();
            out = &files.back();
            fp = (obj_file.buf!=NULL) ? out->open((char*)obj_file.buf) : NULL;
            if (fp==NULL) {
                PRINT_MESG("OBJData::output_obj: ERROR: Object file re-open Error! (%s)\n", obj_file.buf!=NULL ? (char*)obj_file.buf : "");
                free_Buffer(&obj_path);
                free_Buffer(&mtl_path);
                free_Buffer(&obj_file);
                return false;
            }
            free_Buffer(&obj_file);

            file_num++;
            facet_num = 0;
            p_num = 1;
        }

        fprintf(fp, "# \n# SHELL\n");
        OBJFacetGeoNode* facet = obj->geo_node;
        while(facet!=NULL && ok) {
            // 有限でない値と float にキャストできない値は出力しない (ファイルは確定しない)
            for (int i=0; i<facet->num_vertex && ok; i++) {
                if (!_obj_float(facet->vv[i].x) || !_obj_float(facet->vv[i].y) || !_obj_float(facet->vv[i].z) ||
                    !_obj_float(facet->vt[i].u) || !_obj_float(facet->vt[i].v) ||
                    !_obj_float(facet->vn[i].x) || !_obj_float(facet->vn[i].y) || !_obj_float(facet->vn[i].z) ||
                    (this->engine==JBXL_3D_ENGINE_UE &&
                     (!_obj_float_ue(facet->vv[i].x) || !_obj_float_ue(facet->vv[i].y) || !_obj_float_ue(facet->vv[i].z)))) {
                    PRINT_MESG("OBJData::output_obj: ERROR: value is not finite or out of float range. (%s)\n", out->get_path());
                    ok = false;
                }
            }
            if (!ok) break;

            fprintf(fp, "#\n# FACET\n");
            fprintf(fp, "mtllib %s\n", (char*)mtl_path.buf);            // ファイル名

            // 値は従来どおり float に変換した値．書式は _obj_real() (有効桁数 9 で元の float に戻せる．小数点はロケールに依らず '.')．
            // 以前は "%f" (小数点以下 6桁) だったので，小さな値の精度が失われていた
            char n1[LEN_REAL*2], n2[LEN_REAL*2], n3[LEN_REAL*2];
            bool nok = true;
            for (int i=0; i<facet->num_vertex; i++) {
                Vector<float> vv = Vector<float>((float)facet->vv[i].x, (float)facet->vv[i].y, (float)facet->vv[i].z);
                if (this->engine == JBXL_3D_ENGINE_UNITY) {
                    fprintf(fp, "v %s %s %s\n", _obj_real(n1, vv.x, nok), _obj_real(n2, vv.z, nok), _obj_real(n3, -vv.y, nok));                   // for Unity
                }
                else if (this->engine == JBXL_3D_ENGINE_UE) {
                    fprintf(fp, "v %s %s %s\n", _obj_real(n1, vv.x*100.f, nok), _obj_real(n2, vv.y*100.f, nok), _obj_real(n3, vv.z*100.f, nok));  // for UE
                }
                else {
                    fprintf(fp, "v %s %s %s\n", _obj_real(n1, vv.x, nok), _obj_real(n2, vv.y, nok), _obj_real(n3, vv.z, nok));
                }
            }
            for (int i=0; i<facet->num_vertex; i++) {
                UVMap<float> vt = UVMap<float>((float)facet->vt[i].u, (float)facet->vt[i].v);
                fprintf(fp, "vt %s %s\n", _obj_real(n1, vt.u, nok), _obj_real(n2, vt.v, nok));
            }
            for (int i=0; i<facet->num_vertex; i++) {
                Vector<float> vn = Vector<float>((float)facet->vn[i].x, (float)facet->vn[i].y, (float)facet->vn[i].z);
                if (this->engine == JBXL_3D_ENGINE_UNITY) {
                    fprintf(fp, "vn %s %s %s\n", _obj_real(n1, vn.x, nok), _obj_real(n2, vn.z, nok), _obj_real(n3, -vn.y, nok));                  // for Unity
                }
                else {
                    fprintf(fp, "vn %s %s %s\n", _obj_real(n1, vn.x, nok), _obj_real(n2, vn.y, nok), _obj_real(n3, vn.z, nok));                   // for UE or others
                }
            }
            if (!nok) {     // 数値の書式化に失敗した (ファイルを確定しない)
                PRINT_MESG("OBJData::output_obj: ERROR: failed to format a value. (%s)\n", out->get_path());
                ok = false;
                break;
            }
            //
            if (facet->material.buf!=NULL) fprintf(fp, "usemtl %s\n", facet->material.buf+1);  // マテリアル名
            for (int i=0; i<facet->num_index/3; i++) {
                fprintf(fp, "f %d/%d/%d", facet->data_index[i*3  ]+p_num, facet->data_index[i*3  ]+p_num, facet->data_index[i*3  ]+p_num);
                fprintf(fp, " %d/%d/%d ", facet->data_index[i*3+1]+p_num, facet->data_index[i*3+1]+p_num, facet->data_index[i*3+1]+p_num);
                fprintf(fp, "%d/%d/%d\n", facet->data_index[i*3+2]+p_num, facet->data_index[i*3+2]+p_num, facet->data_index[i*3+2]+p_num);
            }
            p_num += facet->num_vertex;
            facet_num++;
            //
            facet = facet->next;
        }
        obj = obj->next;
    }

    if (!out->close()) {
        if (ok) PRINT_MESG("OBJData::output_obj: ERROR: Object file write Error! (%s)\n", out->get_path());
        ok = false;
    }
    free_Buffer(&obj_path);
    free_Buffer(&mtl_path);
    return ok;
}



///////////////////////////////////////////////////////////////////////////////////////////////////
//

void  OBJFacetGeoNode::init(void)
{
    this->material = init_Buffer();
    this->collider = true;
    this->num_index  = 0;
    this->num_vertex = 0;

    this->data_index = NULL;
    this->vv = this->vn = NULL;
    this->vt = NULL;
    this->uvmap_trans = NULL;
    this->next = NULL;
}


void  OBJFacetGeoNode::free(void)
{
    free_Buffer(&(this->material));
    this->num_index  = 0;
    this->num_vertex = 0;

    if (this->data_index!=NULL) ::free(this->data_index);
    this->data_index = NULL;

    // vv, vn, vt はクラス型の配列なので new[] で確保している
    deleteArrayNull(this->vv);
    deleteArrayNull(this->vn);
    deleteArrayNull(this->vt);

    freeAffineTrans(this->uvmap_trans);
    this->uvmap_trans = NULL;

    this->delete_next();
}


void  OBJFacetGeoNode::delete_next(void)
{
    if (next==NULL) return;

    OBJFacetGeoNode* _next = this->next;
    while (_next!=NULL) {
        OBJFacetGeoNode* _curr_node = _next;
        _next = _next->next;
        _curr_node->next = NULL;
        delete(_curr_node);
    }
    this->next = NULL;
}



///////////////////////////////////////////////////////////////////////////////////////////////////
//
//

void  OBJFacetMtlNode::init(void)
{
    this->same_material  = false;

    this->material = init_Buffer();
    this->map_kd   = init_Buffer();
    this->map_ks   = init_Buffer();
    this->map_bump = init_Buffer();
    // material_param は MaterialParam のコンストラクタで初期化済み（init() はコンストラクタからだけ呼ばれる）．
    // MaterialParam は仮想関数を持つので，memset で 0 にすると vptr が壊れる．init() で初期値に戻す．
    this->material_param.init();
    
    this->ka = Vector<double>(1.0, 1.0, 1.0);
    this->kd = Vector<double>(1.0, 1.0, 1.0);
    this->ks = Vector<double>(1.0, 1.0, 1.0);

    this->dd = 1.0;
    this->ni = 1.0;
    this->illum = 2;

    this->next = NULL;
}


void  OBJFacetMtlNode::free(void)
{
    free_Buffer(&(this->material));
    free_Buffer(&(this->map_kd));
    free_Buffer(&(this->map_ks));
    free_Buffer(&(this->map_bump));

    this->material_param.free();
    this->delete_next();
}


void  OBJFacetMtlNode::delete_next(void)
{
    if (this->next==NULL) return;

    OBJFacetMtlNode* _next = this->next;
    while (_next!=NULL) {
        OBJFacetMtlNode* _curr_node = _next;
        _next = _next->next;
        _curr_node->next = NULL;
        delete(_curr_node);
    }
    this->next = NULL;
}


void  OBJFacetMtlNode::setup_params(void)
{
    TextureParam texture = this->material_param.texture;
    TextureParam specmap = this->material_param.specmap;
    TextureParam bumpmap = this->material_param.bumpmap;

    if (texture.isSetTexture()) {       // map_Kd
        this->map_kd = make_Buffer_str(texture.getName());
        canonical_filename_Buffer(&this->map_kd, TRUE);
    }
    if (specmap.isSetTexture()) {       // map_Ks
        this->map_ks = make_Buffer_str(specmap.getName());
        canonical_filename_Buffer(&this->map_ks, TRUE);
    }
    if (bumpmap.isSetTexture()) {       // map_bump
        this->map_bump = make_Buffer_str(bumpmap.getName());
        canonical_filename_Buffer(&this->map_bump, TRUE);
    }

    this->ka = Vector<double>(1.0, 1.0, 1.0);
    this->kd = texture.getColor();
    this->ks = specmap.getColor();

    //this->dd = this->material_param.getTransparent();
    this->dd = texture.getColor(3);
    this->ni = this->material_param.getShininess()*10.;
    if (this->ni<1.0) this->ni = 1.0;

    this->illum = 2;
/*
 0. Color on and Ambient off
 1. Color on and Ambient on
 2. Highlight on
 3. Reflection on and Ray trace on
 4. Transparency: Glass on, Reflection: Ray trace on
 5. Reflection: Fresnel on and Ray trace on
 6. Transparency: Refraction on, Reflection: Fresnel off and Ray trace on
 7. Transparency: Refraction on, Reflection: Fresnel on and Ray trace on
 8. Reflection on and Ray trace off
 9. Transparency: Glass on, Reflection: Ray trace off
10. Casts shadows onto invisible surfaces
*/
    return;
}

