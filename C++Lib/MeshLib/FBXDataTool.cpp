/**
@brief    FBX用 ツール
@file     FBXDataTool.cpp
@author   Fumi.Iseki (C)
*/

#include  "FBXDataTool.h"

#include  <map>
#include  <list>
#include  <cmath>


using namespace jbxl;


///////////////////////////////////////////////////////////////////////////////////////////////////
//

FBXData::~FBXData(void)
{
    DEBUG_MODE PRINT_MESG("FBXData::DESTRUCTOR:\n");
    this->free();
}


void  FBXData::init(void)
{
    this->fbx_name    = init_Buffer();
    this->phantom_out = true;
    this->no_offset   = false;

    this->has_joints  = false;
    this->joints_list = NULL;

    this->forUnity    = true;
    this->forUE       = false;

    this->engine      = JBXL_3D_ENGINE_UE;
    this->affineTrans = NULL;
    this->skeleton.reset();             // コンストラクタの行列を解放してから単位変換にする．skeleton は FBXData が所有する

    this->shells.clear();
    this->affine_done = false;
}


void  FBXData::free(void)
{
    free_Buffer(&(this->fbx_name));
    this->skeleton.free();
    this->delAffineTrans();
    this->affineTrans = NULL;
    
    if (this->joints_list!=NULL) del_tList(&this->joints_list);
    this->joints_list = NULL;

    for (size_t i=0; i<this->shells.size(); i++) freeAffineTrans(this->shells[i].affine);
    this->shells.clear();
    this->affine_done = false;
}


void  FBXData::setEngine(int e)
{
    this->setUnity(false);
    this->setUE(false);
    //
    this->engine = e;
    if (e==JBXL_3D_ENGINE_UNITY)   this->setUnity(true);
    else if (e==JBXL_3D_ENGINE_UE) this->setUE(true);

    return;
}


//void  FBXData::outputFile(const char* fname, const char* out_dirn, const char* ptm_dirn, const char* tex_dirn, const char* bin_dirn)
/**
void  FBXData::outputFile(const char* fname, const char* out_dirn, const char* tex_dirn, const char* bin_dirn)

FBX 7.4 のバイナリ形式のファイル (out_dirn + fname + ".fbx") を出力する．

テクスチャは外部ファイルとして tex_dirn (FBX ファイルからの相対パス) + テクスチャのファイル名で参照する．
execAffineTrans() が実行されていない場合は，ここで実行する．形状の無いデータは出力しない．

@param  fname     出力するファイル名（拡張子は .fbx に変更する）
@param  out_dirn  出力するディレクトリ
@param  tex_dirn  テクスチャのディレクトリ（FBX ファイルからの相対パス）
@param  bin_dirn  未使用
*/
void  FBXData::outputFile(const char* fname, const char* out_dirn, const char* tex_dirn, const char* bin_dirn)
{
    UNUSED(bin_dirn);
    if (fname==NULL) return;

    if (!this->affine_done) this->execAffineTrans();

    int num_facet = 0;
    for (size_t i=0; i<this->shells.size(); i++) num_facet += (int)this->shells[i].facets.size();
    if (num_facet==0) {
        PRINT_MESG("FBXData::outputFile: WARNING: no geometry data. file is not output. (%s)\n", fname);
        return;
    }

    char* packname = pack_head_tail_char(get_file_name(fname), ' ');
    Buffer file_name = make_Buffer_bystr(packname);
    ::free(packname);
    //
    canonical_filename_Buffer(&file_name, TRUE);
    if (file_name.buf[0]=='.') file_name.buf[0] = '_';

    Buffer fbx_path = make_Buffer_bystr(out_dirn!=NULL ? out_dirn : "");
    cat_Buffer(&file_name, &fbx_path);
    change_file_extension_Buffer(&fbx_path, ".fbx");

    FILE* fp = fopen((char*)fbx_path.buf, "wb");
    if (fp==NULL) {
        PRINT_MESG("FBXData::outputFile: ERROR: file open error! (%s)\n", (char*)fbx_path.buf);
    }
    else {
        bool ret = this->output_fbx(fp, tex_dirn);
        if (ferror(fp)) ret = false;
        if (fclose(fp)!=0) ret = false;
        if (!ret) {
            PRINT_MESG("FBXData::outputFile: ERROR: file write error! (%s)\n", (char*)fbx_path.buf);
            remove((char*)fbx_path.buf);        // 不完全なファイルを残さない
        }
    }
    free_Buffer(&fbx_path);
    free_Buffer(&file_name);
    return;
}


//////////////////////////////////////////////////////////////////////////////////////////

void  FBXData::addShell(MeshObjectData* meshdata, bool collider, SkinJointData* joints_data, tList* joints_template)
{
    //PRINT_MESG("FBXData::addShell: start\n");

    // joints_data と joints_template が NULL でなければ，joints_template の所有権はこのオブジェクトに移る．
    // 最初のリストを joints_list として保持し，その後の異なるリストは解放する．既に所有している joints_list 自体が
    // 渡された場合は解放しない．SHELL を追加しない場合も，joints_list 以外は解放する (H-01b)．joints_data は解放しない．
    if (meshdata==NULL) {
        if (joints_data!=NULL && joints_template!=NULL && joints_template!=this->joints_list) del_tList(&joints_template);
        return;
    }

    if (joints_data!=NULL && joints_template!=NULL) {
        if (this->joints_list==NULL && !this->has_joints) {
            this->joints_list = joints_template;
            this->has_joints = true;
        }
        else if (joints_template!=this->joints_list) {
            if (joints_template!=NULL) del_tList(&joints_template);
            joints_template = NULL;
        }
    }

    if (this->affine_done) {
        PRINT_MESG("FBXData::addShell: ERROR: shells cannot be added after execAffineTrans(). the shell is skipped.\n");
        return;
    }
    if (meshdata->affineTrans!=NULL && this->affineTrans==NULL) {
        this->setAffineTrans(*(meshdata->affineTrans));             // 最初の SHELL の変換 (OBJData と同じ)
    }

    // SHELL を追加する．形状は execAffineTrans() でワールド座標に変換する
    this->shells.push_back(FBXShellData());
    FBXShellData& shell = this->shells.back();
    shell.name     = (meshdata->data_name.buf!=NULL) ? (const char*)meshdata->data_name.buf : "Shell";
    shell.collider = collider;
    if (meshdata->affineTrans!=NULL) shell.affine = newAffineTrans(*(meshdata->affineTrans));

    MeshFacetNode* facet = meshdata->facet;
    while (facet!=NULL) {
        if (facet->num_vertex != facet->num_texcrd) {
            PRINT_MESG("FBXData::addShell: Error: missmatch vertex and uvmap number! (%d != %d)\n", facet->num_vertex, facet->num_texcrd);
            facet = facet->next;
            continue;
        }
        if (facet->num_vertex<=0 || facet->num_index<3 || facet->num_index%3!=0 ||
            facet->data_index==NULL || facet->vertex_value==NULL || facet->texcrd_value==NULL) {
            PRINT_MESG("FBXData::addShell: WARNING: the facet has no valid geometry. the facet is skipped.\n");
            facet = facet->next;
            continue;
        }
        bool valid = true;
        for (int i=0; i<facet->num_index; i++) {
            if (facet->data_index[i]<0 || facet->data_index[i]>=facet->num_vertex) { valid = false; break;}
        }
        if (!valid) {
            PRINT_MESG("FBXData::addShell: WARNING: the facet has an invalid index. the facet is skipped.\n");
            facet = facet->next;
            continue;
        }

        // UV Map and PLANAR Texture
        if (facet->material_param.mapping == MATERIAL_MAPPING_PLANAR) {
            Vector<double> scale(1.0, 1.0, 1.0);
            if (meshdata->affineTrans!=NULL) scale = meshdata->affineTrans->getScale();
            facet->generatePlanarUVMap(scale, facet->texcrd_value);
        }
        facet->execAffineTransUVMap(facet->texcrd_value, facet->num_vertex);

        shell.facets.push_back(FBXFacetData());
        FBXFacetData& fd = shell.facets.back();
        fd.material     = (facet->material_id.buf!=NULL) ? (const char*)facet->material_id.buf : "";
        fd.has_material = !facet->same_material;
        if (fd.material.empty()) {
            // テクスチャの無いマテリアルは ID が無いので，FACET 毎に別のマテリアルにする（色の違うマテリアルをまとめない）
            char nm[64];
            snprintf(nm, sizeof(nm), "#MATERIAL_NONAME_%d_%d", (int)this->shells.size()-1, (int)shell.facets.size()-1);
            fd.material     = nm;
            fd.has_material = true;
        }
        fd.glow         = 0.0;
        fd.shininess    = 0.0;
        fd.tex_alpha    = false;
        for (int c=0; c<4; c++) fd.color[c] = 1.0;
        if (fd.has_material) {
            TextureParam texture = facet->material_param.texture;
            if (texture.isSetTexture()) {
                Buffer tex = make_Buffer_str(texture.getName());
                canonical_filename_Buffer(&tex, TRUE);
                fd.texture = (const char*)tex.buf;
                free_Buffer(&tex);
            }
            for (int c=0; c<4; c++) fd.color[c] = texture.getColor(c);
            fd.glow      = facet->material_param.getGlow();
            fd.shininess = facet->material_param.getShininess();
            int  mode    = texture.getAlphaMode();
            fd.tex_alpha = texture.hasAlphaChannel() && (mode==MATERIAL_ALPHA_BLENDING || mode==MATERIAL_ALPHA_MASKING);
        }

        fd.vertex.resize((size_t)facet->num_vertex*3);
        fd.normal.resize((size_t)facet->num_vertex*3);
        fd.uvmap.resize ((size_t)facet->num_vertex*2);
        for (int i=0; i<facet->num_vertex; i++) {
            fd.vertex[i*3]   = facet->vertex_value[i].x;
            fd.vertex[i*3+1] = facet->vertex_value[i].y;
            fd.vertex[i*3+2] = facet->vertex_value[i].z;
            Vector<double> nv(0.0, 0.0, 1.0);
            if (facet->normal_value!=NULL) nv = facet->normal_value[i];
            fd.normal[i*3]   = nv.x;
            fd.normal[i*3+1] = nv.y;
            fd.normal[i*3+2] = nv.z;
            fd.uvmap[i*2]    = facet->texcrd_value[i].u;
            fd.uvmap[i*2+1]  = facet->texcrd_value[i].v;
        }
        fd.index.assign(facet->data_index, facet->data_index + facet->num_index);

        facet = facet->next;
    }
    if (shell.facets.empty()) {         // 形状の無い SHELL は追加しない
        freeAffineTrans(shell.affine);
        this->shells.pop_back();
    }

    //
    this->phantom_out = true;
    if (collider) {
        this->phantom_out = false;
    }

    //
    if (this->has_joints && this->joints_list!=NULL) {
        
    }

    return;
}


/**
Vector<double>  FBXData::execAffineTrans(void)

FBXデータの 原点縮退変換を行う．
no_offset が trueの場合，データの中心を原点に戻し，実際の位置をオフセットで返す．
*/
Vector<double>  FBXData::execAffineTrans(void)
{
    Vector<double> center(0.0, 0.0, 0.0);
    if (this->affine_done) return center;
    this->affine_done = true;

    // OBJData と同じく，最初の SHELL の位置を中心にする
    if (this->no_offset && !this->shells.empty() && this->shells[0].affine!=NULL) {
        center = this->shells[0].affine->getShift();
    }

    for (size_t s=0; s<this->shells.size(); s++) {
        FBXShellData& shell = this->shells[s];
        AffineTrans<double>* affine = shell.affine;
        Vector<double> scale(1.0, 1.0, 1.0);
        if (affine!=NULL) scale = affine->getScale();
        for (size_t f=0; f<shell.facets.size(); f++) {
            FBXFacetData& fd = shell.facets[f];
            size_t num = fd.vertex.size()/3;
            for (size_t i=0; i<num; i++) {
                Vector<double> vv(fd.vertex[i*3], fd.vertex[i*3+1], fd.vertex[i*3+2]);
                Vector<double> vn(fd.normal[i*3], fd.normal[i*3+1], fd.normal[i*3+2]);
                if (affine!=NULL) {
                    vv = affine->execTrans(vv);
                    // 法線は拡大縮小の逆数を掛けてから回転する（拡大縮小が等方でない場合も面に垂直になる）
                    if (scale.x!=0.0) vn.x /= scale.x;
                    if (scale.y!=0.0) vn.y /= scale.y;
                    if (scale.z!=0.0) vn.z /= scale.z;
                    vn = affine->execRotation(vn);
                }
                vv = vv - center;
                double len = sqrt(vn.x*vn.x + vn.y*vn.y + vn.z*vn.z);
                if (std::isfinite(len) && len>Zero_Eps) vn = vn/len;
                else vn = Vector<double>(0.0, 0.0, 1.0);
                fd.vertex[i*3] = vv.x; fd.vertex[i*3+1] = vv.y; fd.vertex[i*3+2] = vv.z;
                fd.normal[i*3] = vn.x; fd.normal[i*3+1] = vn.y; fd.normal[i*3+2] = vn.z;
            }
        }
        freeAffineTrans(shell.affine);
    }
    return center;
}


///////////////////////////////////////////////////////////////////////////////////////////////////
// FBX バイナリ形式の書き出し
//
// ノード: EndOffset(uint32) NumProperties(uint32) PropertyListLen(uint32) NameLen(uint8) Name Properties 子ノード [NULL レコード]
// プロパティ: 型の文字 + 値（リトルエンディアン）．'I' int32, 'L' int64, 'D' double, 'C' bool, 'S' 文字列, 'd' double の配列, 'i' int32 の配列
// 配列: ArrayLength(uint32) Encoding(uint32, 0: 圧縮無し) CompressedLength(uint32) データ
// ノードのリストは 13 バイトの NULL レコード（全て 0）で終わる．
//

namespace {

static void  _fbx_put_u8 (std::string& o, unsigned char v) { o.push_back((char)v);}
static void  _fbx_put_u32(std::string& o, unsigned int v)  { for (int i=0; i<4; i++) o.push_back((char)((v>>(8*i))&0xff));}
static void  _fbx_put_u64(std::string& o, unsigned long long v) { for (int i=0; i<8; i++) o.push_back((char)((v>>(8*i))&0xff));}
static void  _fbx_put_dbl(std::string& o, double v) { unsigned long long u; memcpy(&u, &v, 8); _fbx_put_u64(o, u);}
static void  _fbx_set_u32(std::string& o, size_t pos, unsigned int v) { for (int i=0; i<4; i++) o[pos+i] = (char)((v>>(8*i))&0xff);}


class  FBXNode
{
public:
    std::string name;
    std::string props;                  ///< 符号化したプロパティの列
    unsigned int num_props;
    std::list<FBXNode> children;        ///< std::list なので，子を追加しても既存の子への参照は無効にならない

    FBXNode(const char* n="") : name(n), num_props(0) {}

    FBXNode& add(const char* n) { children.push_back(FBXNode(n)); return children.back();}

    FBXNode& I(int v)       { props.push_back('I'); _fbx_put_u32(props, (unsigned int)v); num_props++; return *this;}
    FBXNode& L(long long v) { props.push_back('L'); _fbx_put_u64(props, (unsigned long long)v); num_props++; return *this;}
    FBXNode& D(double v)    { props.push_back('D'); _fbx_put_dbl(props, v); num_props++; return *this;}
    FBXNode& C(bool v)      { props.push_back('C'); _fbx_put_u8(props, v ? 1 : 0); num_props++; return *this;}
    FBXNode& S(const std::string& v) {
        props.push_back('S'); _fbx_put_u32(props, (unsigned int)v.size()); props.append(v); num_props++; return *this;
    }
    FBXNode& Darray(const std::vector<double>& v) {
        props.push_back('d'); _fbx_put_u32(props, (unsigned int)v.size()); _fbx_put_u32(props, 0); _fbx_put_u32(props, (unsigned int)(v.size()*8));
        for (size_t i=0; i<v.size(); i++) _fbx_put_dbl(props, v[i]);
        num_props++; return *this;
    }
    FBXNode& Iarray(const std::vector<int>& v) {
        props.push_back('i'); _fbx_put_u32(props, (unsigned int)v.size()); _fbx_put_u32(props, 0); _fbx_put_u32(props, (unsigned int)(v.size()*4));
        for (size_t i=0; i<v.size(); i++) _fbx_put_u32(props, (unsigned int)v[i]);
        num_props++; return *this;
    }

    // Properties70 の P ノード
    FBXNode& P(const char* pn, const char* type, const char* label, const char* flags) {
        FBXNode& p = add("P"); p.S(pn).S(type).S(label).S(flags); return p;
    }

    // 書き出し．out の先頭がファイルの先頭．EndOffset が 32bit を越える場合は false
    bool  write(std::string& out, bool is_last) const {
        size_t start = out.size();
        _fbx_put_u32(out, 0);                               // EndOffset（後で設定）
        _fbx_put_u32(out, num_props);
        _fbx_put_u32(out, (unsigned int)props.size());
        _fbx_put_u8 (out, (unsigned char)name.size());
        out.append(name);
        out.append(props);
        bool ret = true;
        size_t n = 0;
        for (std::list<FBXNode>::const_iterator it=children.begin(); it!=children.end(); ++it) {
            n++;
            if (!it->write(out, n==children.size())) ret = false;
        }
        // 子ノードがある場合と，プロパティも子ノードも無い（最後でない）ノードは NULL レコードで終える
        if (!children.empty() || (num_props==0 && !is_last)) out.append(13, '\0');
        if (out.size()>0xffffffffULL) return false;
        _fbx_set_u32(out, start, (unsigned int)out.size());
        return ret;
    }
};


// "名前\x00\x01クラス" の形式のオブジェクト名
static std::string  _fbx_name(const std::string& name, const char* cls)
{
    std::string n = name;
    n.push_back('\0'); n.push_back('\x01');
    n.append(cls);
    return n;
}

}   // namespace


/**
bool  FBXData::output_fbx(FILE* fp, const char* tex_dirn)

FBX 7.4 のバイナリ形式でデータを書き出す．

- 頂点はワールド座標（execAffineTrans() の後）．エンジン毎に OBJData と同じ座標変換を行い，GlobalSettings に軸と単位を設定する．
  - Unity: (x, z, -y)，Y-up，メートル（UnitScaleFactor = 100）
  - UE:    (x*100, y*100, z*100)，Z-up，センチメートル（UnitScaleFactor = 1）
  - その他: (x, y, z)，Z-up，メートル（UnitScaleFactor = 100）
- SHELL 毎に Model と Geometry を作る．Geometry には SHELL の全ての FACET を入れ，FACET のマテリアルを
  LayerElementMaterial (ByPolygon) で指定する．法線は ByPolygonVertex，UV は ByPolygonVertex (IndexToDirect)．
- マテリアルは ID 毎に1つ，テクスチャはファイル名毎に1つ作る（Texture と Video）．

@retval true   成功
@retval false  失敗（データが大き過ぎる，書き込みエラー）
*/
bool  FBXData::output_fbx(FILE* fp, const char* tex_dirn)
{
    if (fp==NULL) return false;

    std::string tex_path = (tex_dirn!=NULL) ? tex_dirn : "";
    for (size_t i=0; i<tex_path.size(); i++) if (tex_path[i]=='\\') tex_path[i] = '/';

    // 軸と単位
    int    up_axis = 2, up_sign = 1, front_axis = 1, front_sign = -1, coord_axis = 0, coord_sign = 1;
    double unit_scale = 100.0;
    if (this->engine==JBXL_3D_ENGINE_UNITY) {
        up_axis = 1; up_sign = 1; front_axis = 2; front_sign = 1; coord_axis = 0; coord_sign = 1;
    }
    else if (this->engine==JBXL_3D_ENGINE_UE) {
        unit_scale = 1.0;
    }

    // ID
    long long next_id = 1000000;
    std::map<std::string, long long> mat_ids;           // マテリアル ID → オブジェクト ID
    std::map<std::string, const FBXFacetData*> mat_def; // マテリアル ID → 値を持つ FACET
    std::map<std::string, long long> tex_ids;           // テクスチャのファイル名 → Texture の ID
    std::map<std::string, long long> vid_ids;           // テクスチャのファイル名 → Video の ID
    std::vector<std::string> mat_order, tex_order;

    for (size_t s=0; s<this->shells.size(); s++) {
        for (size_t f=0; f<this->shells[s].facets.size(); f++) {
            const FBXFacetData& fd = this->shells[s].facets[f];
            if (mat_ids.find(fd.material)==mat_ids.end()) {
                mat_ids[fd.material] = next_id++;
                mat_order.push_back(fd.material);
            }
            if (fd.has_material && mat_def.find(fd.material)==mat_def.end()) mat_def[fd.material] = &fd;
        }
    }
    for (size_t m=0; m<mat_order.size(); m++) {
        std::map<std::string, const FBXFacetData*>::iterator it = mat_def.find(mat_order[m]);
        if (it!=mat_def.end() && !it->second->texture.empty() && tex_ids.find(it->second->texture)==tex_ids.end()) {
            tex_ids[it->second->texture] = next_id++;
            vid_ids[it->second->texture] = next_id++;
            tex_order.push_back(it->second->texture);
        }
    }

    FBXNode root;

    // ヘッダ（時刻は固定値．FileId，CreationTime とファイルの末尾の値は他の実装と同じ固定値を使う）
    FBXNode& hdr = root.add("FBXHeaderExtension");
    hdr.add("FBXHeaderVersion").I(1003);
    hdr.add("FBXVersion").I(FBXDATATOOL_VERSION);
    hdr.add("EncryptionType").I(0);
    FBXNode& tms = hdr.add("CreationTimeStamp");
    tms.add("Version").I(1000);
    tms.add("Year").I(1970); tms.add("Month").I(1); tms.add("Day").I(1);
    tms.add("Hour").I(10); tms.add("Minute").I(0); tms.add("Second").I(0); tms.add("Millisecond").I(0);
    hdr.add("Creator").S(FBXDATATOOL_STR_TOOL);
    static const char file_id[16] = {'\x28','\xb3','\x2a','\xeb','\xb6','\x24','\xcc','\xc2','\xbf','\xc8','\xb0','\x2a','\xa9','\x2b','\xfc','\xf1'};
    {
        FBXNode& fid = root.add("FileId");
        fid.props.push_back('R'); _fbx_put_u32(fid.props, 16); fid.props.append(file_id, 16); fid.num_props++;
    }
    root.add("CreationTime").S("1970-01-01 10:00:00:000");
    root.add("Creator").S(FBXDATATOOL_STR_TOOL);

    // GlobalSettings
    FBXNode& gs = root.add("GlobalSettings");
    gs.add("Version").I(1000);
    FBXNode& gp = gs.add("Properties70");
    gp.P("UpAxis", "int", "Integer", "").I(up_axis);
    gp.P("UpAxisSign", "int", "Integer", "").I(up_sign);
    gp.P("FrontAxis", "int", "Integer", "").I(front_axis);
    gp.P("FrontAxisSign", "int", "Integer", "").I(front_sign);
    gp.P("CoordAxis", "int", "Integer", "").I(coord_axis);
    gp.P("CoordAxisSign", "int", "Integer", "").I(coord_sign);
    gp.P("OriginalUpAxis", "int", "Integer", "").I(up_axis);
    gp.P("OriginalUpAxisSign", "int", "Integer", "").I(up_sign);
    gp.P("UnitScaleFactor", "double", "Number", "").D(unit_scale);
    gp.P("OriginalUnitScaleFactor", "double", "Number", "").D(unit_scale);
    gp.P("AmbientColor", "ColorRGB", "Color", "").D(0.0).D(0.0).D(0.0);
    gp.P("DefaultCamera", "KString", "", "").S("Producer Perspective");
    gp.P("TimeMode", "enum", "", "").I(11);
    gp.P("TimeSpanStart", "KTime", "Time", "").L(0);
    gp.P("TimeSpanStop", "KTime", "Time", "").L(46186158000LL);
    gp.P("CustomFrameRate", "double", "Number", "").D(24.0);

    // Documents, References
    FBXNode& docs = root.add("Documents");
    docs.add("Count").I(1);
    FBXNode& doc = docs.add("Document");
    doc.L(next_id++).S("").S("Scene");
    FBXNode& dp = doc.add("Properties70");
    dp.P("SourceObject", "object", "", "");
    dp.P("ActiveAnimStackName", "KString", "", "").S("");
    doc.add("RootNode").L(0);
    root.add("References");

    // Definitions
    int num_shell = (int)this->shells.size();
    int num_mat   = (int)mat_order.size();
    int num_tex   = (int)tex_order.size();
    FBXNode& defs = root.add("Definitions");
    defs.add("Version").I(100);
    defs.add("Count").I(1 + num_shell*2 + num_mat + num_tex*2);
    defs.add("ObjectType").S("GlobalSettings").add("Count").I(1);
    defs.add("ObjectType").S("Model").add("Count").I(num_shell);
    defs.add("ObjectType").S("Geometry").add("Count").I(num_shell);
    if (num_mat>0) defs.add("ObjectType").S("Material").add("Count").I(num_mat);
    if (num_tex>0) {
        defs.add("ObjectType").S("Texture").add("Count").I(num_tex);
        defs.add("ObjectType").S("Video").add("Count").I(num_tex);
    }

    FBXNode& objs = root.add("Objects");
    FBXNode  conns("Connections");

    // Model と Geometry
    for (size_t s=0; s<this->shells.size(); s++) {
        const FBXShellData& shell = this->shells[s];
        long long model_id = next_id++;
        long long geom_id  = next_id++;

        std::vector<double> vertex, normal, uvmap;
        std::vector<int>    pindex, uvindex, materials;
        std::vector<std::string> shell_mats;            // この Model に接続するマテリアル（順番がインデックス）
        int base = 0;
        for (size_t f=0; f<shell.facets.size(); f++) {
            const FBXFacetData& fd = shell.facets[f];
            int mat_no = -1;
            for (size_t m=0; m<shell_mats.size(); m++) if (shell_mats[m]==fd.material) { mat_no = (int)m; break;}
            if (mat_no<0) { mat_no = (int)shell_mats.size(); shell_mats.push_back(fd.material);}

            size_t num = fd.vertex.size()/3;
            for (size_t i=0; i<num; i++) {
                double x = fd.vertex[i*3], y = fd.vertex[i*3+1], z = fd.vertex[i*3+2];
                if (this->engine==JBXL_3D_ENGINE_UNITY) { double t = y; y = z; z = -t;}
                else if (this->engine==JBXL_3D_ENGINE_UE) { x *= 100.0; y *= 100.0; z *= 100.0;}
                vertex.push_back(x); vertex.push_back(y); vertex.push_back(z);
                uvmap.push_back(fd.uvmap[i*2]); uvmap.push_back(fd.uvmap[i*2+1]);
            }
            for (size_t i=0; i<fd.index.size(); i+=3) {
                for (int k=0; k<3; k++) {
                    int idx = fd.index[i+k];
                    int vno = base + idx;
                    pindex.push_back((k==2) ? ~vno : vno);      // 多角形の最後の頂点は (-index - 1)
                    uvindex.push_back(vno);
                    double nx = fd.normal[idx*3], ny = fd.normal[idx*3+1], nz = fd.normal[idx*3+2];
                    if (this->engine==JBXL_3D_ENGINE_UNITY) { double t = ny; ny = nz; nz = -t;}
                    normal.push_back(nx); normal.push_back(ny); normal.push_back(nz);
                }
                materials.push_back(mat_no);
            }
            base += (int)num;
        }
        if (vertex.size()/3>0x7fffffffULL || pindex.size()>0x7fffffffULL) return false;

        FBXNode& model = objs.add("Model");
        model.L(model_id).S(_fbx_name(shell.name, "Model")).S("Mesh");
        model.add("Version").I(232);
        FBXNode& mp = model.add("Properties70");
        mp.P("DefaultAttributeIndex", "int", "Integer", "").I(0);
        mp.P("InheritType", "enum", "", "").I(1);
        model.add("MultiLayer").I(0);
        model.add("MultiTake").I(0);
        model.add("Shading").C(true);
        model.add("Culling").S("CullingOff");

        FBXNode& geom = objs.add("Geometry");
        geom.L(geom_id).S(_fbx_name(shell.name, "Geometry")).S("Mesh");
        geom.add("Properties70");
        geom.add("GeometryVersion").I(124);
        geom.add("Vertices").Darray(vertex);
        geom.add("PolygonVertexIndex").Iarray(pindex);
        FBXNode& ln = geom.add("LayerElementNormal");
        ln.I(0);
        ln.add("Version").I(101);
        ln.add("Name").S("");
        ln.add("MappingInformationType").S("ByPolygonVertex");
        ln.add("ReferenceInformationType").S("Direct");
        ln.add("Normals").Darray(normal);
        FBXNode& lu = geom.add("LayerElementUV");
        lu.I(0);
        lu.add("Version").I(101);
        lu.add("Name").S("UVMap");
        lu.add("MappingInformationType").S("ByPolygonVertex");
        lu.add("ReferenceInformationType").S("IndexToDirect");
        lu.add("UV").Darray(uvmap);
        lu.add("UVIndex").Iarray(uvindex);
        FBXNode& lm = geom.add("LayerElementMaterial");
        lm.I(0);
        lm.add("Version").I(101);
        lm.add("Name").S("");
        lm.add("MappingInformationType").S("ByPolygon");
        lm.add("ReferenceInformationType").S("IndexToDirect");
        lm.add("Materials").Iarray(materials);
        FBXNode& ly = geom.add("Layer");
        ly.I(0);
        ly.add("Version").I(100);
        const char* elems[3] = {"LayerElementNormal", "LayerElementUV", "LayerElementMaterial"};
        for (int e=0; e<3; e++) {
            FBXNode& le = ly.add("LayerElement");
            le.add("Type").S(elems[e]);
            le.add("TypedIndex").I(0);
        }

        conns.add("C").S("OO").L(model_id).L(0);
        conns.add("C").S("OO").L(geom_id).L(model_id);
        for (size_t m=0; m<shell_mats.size(); m++) conns.add("C").S("OO").L(mat_ids[shell_mats[m]]).L(model_id);
    }

    // Material
    for (size_t m=0; m<mat_order.size(); m++) {
        const std::string& mid = mat_order[m];
        std::map<std::string, const FBXFacetData*>::iterator it = mat_def.find(mid);
        const FBXFacetData* fd = (it!=mat_def.end()) ? it->second : NULL;
        double r = 1.0, g = 1.0, b = 1.0, a = 1.0, glow = 0.0, shine = 0.0;
        if (fd!=NULL) { r = fd->color[0]; g = fd->color[1]; b = fd->color[2]; a = fd->color[3]; glow = fd->glow; shine = fd->shininess;}
        if (!(a>=0.0)) a = 1.0;
        if (a>1.0) a = 1.0;

        std::string mname = mid;
        if (!mname.empty() && mname[0]=='#') mname = mname.substr(1);     // OBJData と同じく先頭の # を除く
        if (mname.empty()) mname = "Material";

        FBXNode& mat = objs.add("Material");
        mat.L(mat_ids[mid]).S(_fbx_name(mname, "Material")).S("");
        mat.add("Version").I(102);
        mat.add("ShadingModel").S("phong");
        mat.add("MultiLayer").I(0);
        FBXNode& pp = mat.add("Properties70");
        pp.P("DiffuseColor", "Color", "", "A").D(r).D(g).D(b);
        pp.P("DiffuseFactor", "Number", "", "A").D(1.0);
        pp.P("EmissiveColor", "Color", "", "A").D(glow*r).D(glow*g).D(glow*b);
        pp.P("EmissiveFactor", "Number", "", "A").D(glow>0.0 ? 1.0 : 0.0);
        pp.P("SpecularColor", "Color", "", "A").D(shine).D(shine).D(shine);
        pp.P("SpecularFactor", "Number", "", "A").D(shine>0.0 ? 1.0 : 0.0);
        pp.P("ShininessExponent", "Number", "", "A").D(2.0 + shine*98.0);
        pp.P("TransparentColor", "Color", "", "A").D(1.0).D(1.0).D(1.0);
        pp.P("TransparencyFactor", "Number", "", "A").D(1.0 - a);
        pp.P("Opacity", "double", "Number", "").D(a);

        if (fd!=NULL && !fd->texture.empty()) {
            conns.add("C").S("OP").L(tex_ids[fd->texture]).L(mat_ids[mid]).S("DiffuseColor");
        }
    }

    // Texture と Video
    for (size_t t=0; t<tex_order.size(); t++) {
        const std::string& tname = tex_order[t];
        std::string path = tex_path + tname;
        bool alpha = false;
        for (std::map<std::string, const FBXFacetData*>::iterator it=mat_def.begin(); it!=mat_def.end(); ++it) {
            if (it->second->texture==tname && it->second->tex_alpha) { alpha = true; break;}
        }

        FBXNode& tex = objs.add("Texture");
        tex.L(tex_ids[tname]).S(_fbx_name(tname, "Texture")).S("");
        tex.add("Type").S("TextureVideoClip");
        tex.add("Version").I(202);
        tex.add("TextureName").S(_fbx_name(tname, "Texture"));
        FBXNode& tp = tex.add("Properties70");
        tp.P("UVSet", "KString", "", "").S("UVMap");
        tp.P("UseMaterial", "bool", "", "").I(1);
        tex.add("Media").S(_fbx_name(tname, "Video"));
        tex.add("FileName").S(path);
        tex.add("RelativeFilename").S(path);
        tex.add("ModelUVTranslation").D(0.0).D(0.0);
        tex.add("ModelUVScaling").D(1.0).D(1.0);
        tex.add("Texture_Alpha_Source").S(alpha ? "Alpha_Black" : "None");
        tex.add("Cropping").I(0).I(0).I(0).I(0);

        FBXNode& vid = objs.add("Video");
        vid.L(vid_ids[tname]).S(_fbx_name(tname, "Video")).S("Clip");
        vid.add("Type").S("Clip");
        FBXNode& vp = vid.add("Properties70");
        vp.P("Path", "KString", "XRefUrl", "").S(path);
        vp.P("RelPath", "KString", "XRefUrl", "").S(path);
        vid.add("UseMipMap").I(0);
        vid.add("Filename").S(path);
        vid.add("RelativeFilename").S(path);

        conns.add("C").S("OO").L(vid_ids[tname]).L(tex_ids[tname]);
    }

    root.children.push_back(conns);
    FBXNode& takes = root.add("Takes");
    takes.add("Current").S("");

    // ファイルの書き出し
    std::string out;
    out.append("Kaydara FBX Binary  ", 20);
    out.push_back('\0'); out.push_back('\x1a'); out.push_back('\0');
    _fbx_put_u32(out, FBXDATATOOL_VERSION);
    size_t n = 0;
    for (std::list<FBXNode>::const_iterator it=root.children.begin(); it!=root.children.end(); ++it) {
        n++;
        if (!it->write(out, n==root.children.size())) return false;
    }
    out.append(13, '\0');                               // トップレベルのリストの終わり

    // フッタ
    static const char foot_id[16]  = {'\xfa','\xbc','\xab','\x09','\xd0','\xc8','\xd4','\x66','\xb1','\x76','\xfb','\x83','\x1c','\xf7','\x26','\x7e'};
    static const char foot_end[16] = {'\xf8','\x5a','\x8c','\x6a','\xde','\xf5','\xd9','\x7e','\xec','\xe9','\x0c','\xe3','\x75','\x8f','\x29','\x0b'};
    out.append(foot_id, 16);
    out.append(4, '\0');
    size_t pad = ((out.size() + 15) & ~(size_t)15) - out.size();
    if (pad==0) pad = 16;
    out.append(pad, '\0');
    _fbx_put_u32(out, FBXDATATOOL_VERSION);
    out.append(120, '\0');
    out.append(foot_end, 16);
    if (out.size()>0xffffffffULL) return false;

    return (fwrite(out.data(), 1, out.size(), fp)==out.size());
}

