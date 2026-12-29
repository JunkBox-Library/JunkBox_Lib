/**
@brief    FBX用 ツール
@file     FBXDataTool.cpp
@author   Fumi.Iseki (C)
*/

#include  "FBXDataTool.h"

#include  <map>
#include  <list>
#include  <cmath>
#include  <new>
#include  <stdexcept>
#include  <string>

#ifndef WIN32
#include  <sys/types.h>
#include  <sys/stat.h>
#endif


using namespace jbxl;


#define  FBX_U32_MAX    0xffffffffULL

namespace {

// ファイルの大きさと 32bit の各フィールドの上限．FBX_U32_MAX より大きくしてはならない．
// 試験では小さな値にして境界の判定を確認する（4GB のデータを作らずに試験するため）．
static unsigned long long  _fbx_limit = FBX_U32_MAX;

#ifdef FBXDATA_TEST_HOOKS
// 試験専用の失敗の注入（FBXDATA_TEST_HOOKS を定義して，このソースを試験プログラムに取り込んだ場合だけ有効）．
// _fbx_test_point に注入する場所の番号，_fbx_test_count に何回目で失敗させるか (1 以上)，_fbx_test_kind に例外の種類
// (0: std::bad_alloc，1: std::length_error) を設定する．製品のビルドでは FBX_TEST_POINT() は何もしない．
static int  _fbx_test_point = 0;
static int  _fbx_test_count = 0;
static int  _fbx_test_kind  = 0;
#define  FBX_TEST_POINT(n)  do { if (_fbx_test_point==(n) && _fbx_test_count>0 && --_fbx_test_count==0) { \
                                _fbx_test_point = 0; if (_fbx_test_kind==1) throw std::length_error("test"); throw std::bad_alloc(); } } while(0)
// 例外ではなく失敗 (true) を返す注入（システムコールの失敗の代わり）
#define  FBX_TEST_FAIL(n)   (_fbx_test_point==(n) && _fbx_test_count>0 && --_fbx_test_count==0 && (_fbx_test_point = 0, true))
// 一時ファイルの書き込み中の許可属性の記録 (fstat()．POSIX のみ)．[0]: 作成直後，[1]: 書き込み完了後 (許可属性の引き継ぎの直前)．取得できない場合は -1
static int  _fbx_test_tmp_mode[2] = {-1, -1};
#ifndef WIN32
#define  FBX_TEST_TMP_MODE(i, fp)  do { struct stat _st; _fbx_test_tmp_mode[i] = (fstat(fileno(fp), &_st)==0) ? (int)(_st.st_mode & 07777) : -1; } while(0)
#else
#define  FBX_TEST_TMP_MODE(i, fp)
#endif
#else
#define  FBX_TEST_POINT(n)
#define  FBX_TEST_FAIL(n)   false
#define  FBX_TEST_TMP_MODE(i, fp)
#endif

}   // namespace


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
    this->affine_done  = false;
    this->data_error   = false;
    this->output_error = FBXDATA_ERR_NONE;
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
    this->data_error  = false;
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


static const char*  _fbx_error_string(int err)
{
    switch (err) {
        case FBXDATA_ERR_DATA:   return "some shells could not be added";
        case FBXDATA_ERR_SIZE:   return "the data exceed the limits of FBX 7.4";
        case FBXDATA_ERR_MEMORY: return "no more memory";
        case FBXDATA_ERR_OPEN:   return "file open error";
        case FBXDATA_ERR_WRITE:  return "file write error";
        case FBXDATA_ERR_CLOSE:  return "file close error";
        case FBXDATA_ERR_RENAME: return "file rename error";
        default: break;
    }
    return "unknown error";
}


/*
static int  _fbx_replace_file(const char* src, const char* dst)

ファイル src (出力の一時ファイル) の名前を dst に変える．dst が既にあれば置き換える．置き換えに失敗した場合は，
src も dst も削除しない（呼出し側が自分で作った src だけを削除する）．

- POSIX: rename()．同じディレクトリ内の名前の変更で，dst が既にあれば置き換える．
- Windows: rename() は dst が存在すると失敗するので，MoveFileExA(MOVEFILE_REPLACE_EXISTING) を使う（JunkBox_Libpp の
  gz_tool.cpp の replace_file() と同じ API）．同じディレクトリ内なので MOVEFILE_COPY_ALLOWED は付けない（コピーと削除に
  ならないように）．MOVEFILE_WRITE_THROUGH は移動が終わるまで戻らないようにする．事前に dst を削除しない．
  パスは ANSI 文字列 (fopen() 等と同じ) なので A 版を明示する．

@retval 0  成功
@retval -1 失敗
*/
static int  _fbx_replace_file(const char* src, const char* dst)
{
#ifdef WIN32
    return MoveFileExA(src, dst, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) ? 0 : -1;
#else
    return rename(src, dst)==0 ? 0 : -1;
#endif
}


/*
static bool  _fbx_output_path(const char* fname, const char* out_dirn, std::string& path, std::string& dirn)

出力ファイルのパス (out_dirn + 正規化したファイル名，拡張子は .fbx) と，そのディレクトリ (一時ファイルを作る場所) を作る．
ファイル名の正規化は従来 (OBJData 等) と同じ．Buffer の連結や拡張子の変更は失敗を返さないので，ここでは std::string で
組み立てる (確保の失敗は std::bad_alloc で呼出し側に伝わる)．

@retval true  成功
@retval false ファイル名の確保に失敗した
*/
static bool  _fbx_output_path(const char* fname, const char* out_dirn, std::string& path, std::string& dirn)
{
    char* packname = pack_head_tail_char(get_file_name(fname), ' ');
    if (packname==NULL) return false;
    Buffer file_name = make_Buffer_bystr(packname);
    ::free(packname);
    if (file_name.buf==NULL) return false;
    canonical_filename_Buffer(&file_name, TRUE);
    if (file_name.buf[0]=='.') file_name.buf[0] = '_';
    std::string name;
    try {
        name = (const char*)file_name.buf;
    }
    catch (...) {
        free_Buffer(&file_name);
        throw;
    }
    free_Buffer(&file_name);

    path = (out_dirn!=NULL) ? out_dirn : "";
    path += name;
    // 拡張子を .fbx にする (change_file_extension_Buffer() と同じ: ディレクトリの区切りより後の最後の '.' 以降を置き換える)
    size_t pos = path.find_last_of("./\\");
    if (pos!=std::string::npos && path[pos]=='.') path.erase(pos);
    path += ".fbx";

    size_t sep = path.find_last_of("/\\");
    if (sep==std::string::npos) dirn = "";
    else dirn = path.substr(0, sep + 1);
    return true;
}


/*
static bool  _fbx_keep_file_mode(FILE* fp, const char* path)

POSIX で，置き換える既存のファイル path が通常のファイルの場合は，その許可属性 (下位 9 ビット) を一時ファイルに設定する．
一時ファイルは create_temp_file() で作るので，作成時の許可属性は 0600 (umask によってさらに制限され得る) で，書き込み中は
グループとその他のユーザーに読み書きを許さない．新規の場合はこの 0600 以下の許可属性のまま確定する (プロセスの umask は変更しない)．
path がシンボリックリンク等の通常のファイルでない場合 (lstat()) は何もしない (置き換えるのはリンク自体で，リンク先は変更しない．
新規と同じ 0600 以下の通常のファイルになる)．
setuid 等の上位のビット，所有者，ACL 等は引き継がない．Windows では何もしない．
書き込みが終わってから，置き換える直前に呼ぶ．失敗した場合は false (出力を確定しない)．
*/
static bool  _fbx_keep_file_mode(FILE* fp, const char* path)
{
#ifdef WIN32
    UNUSED(fp);
    UNUSED(path);
    return true;
#else
    if (FBX_TEST_FAIL(40)) return false;
    struct stat st;
    if (lstat(path, &st)!=0 || !S_ISREG(st.st_mode)) return true;   // 新規 (又は通常のファイルではない)
    return fchmod(fileno(fp), st.st_mode & 0777)==0;
#endif
}


//void  FBXData::outputFile(const char* fname, const char* out_dirn, const char* ptm_dirn, const char* tex_dirn, const char* bin_dirn)
/**
bool  FBXData::outputFile(const char* fname, const char* out_dirn, const char* tex_dirn, const char* bin_dirn)

FBX 7.4 のバイナリ形式のファイル (out_dirn + fname + ".fbx") を出力する．

テクスチャは外部ファイルとして tex_dirn (FBX ファイルからの相対パス) + テクスチャのファイル名で参照する．
execAffineTrans() が実行されていない場合は，ここで実行する．形状の無いデータは出力しない（エラーではない）．

出力ファイルと同じディレクトリに，他と重ならない名前の一時ファイルを create_temp_file() で新規に作成して
(O_CREAT|O_EXCL，POSIX では許可属性 0600．既存のファイルやシンボリックリンクには書き込まない) 書き出し，
既存の通常のファイルを置き換える場合はその許可属性を設定して (_fbx_keep_file_mode())，fflush()，ferror()，fclose() が
成功した場合だけ出力ファイルに置き換える (_fbx_replace_file())．失敗した場合は自分で作った一時ファイルだけを削除し，
既存の出力ファイルは削除も変更もしない．同じ出力ファイルを複数のプロセスが同時に書く場合は，それぞれの一時ファイルに
書いてから置き換えるので内容は混ざらない（最後に置き換えたものが残る）．
POSIX の許可属性: 新規の FBX は 0600 (umask でさらに制限され得る．共有する場合は出力後に設定する)．既存の通常のファイルを
置き換えた場合はその下位 9 ビットを保つ．Windows では一時ファイルを _O_EXCL で作り，既定のアクセス制御になる (POSIX の 0600 と同じではない)．
失敗の理由は output_error (FBXDATA_ERR_*) に設定する．addShell() や execAffineTrans() で失敗している場合
(data_error) は，その理由を保ったまま失敗を返す．

@param  fname     出力するファイル名（拡張子は .fbx に変更する）
@param  out_dirn  出力するディレクトリ
@param  tex_dirn  テクスチャのディレクトリ（FBX ファイルからの相対パス）
@param  bin_dirn  未使用

@retval true   出力した，または形状が無いので出力しなかった
@retval false  出力に失敗した (output_error に理由)
*/
bool  FBXData::outputFile(const char* fname, const char* out_dirn, const char* tex_dirn, const char* bin_dirn)
{
    UNUSED(bin_dirn);
    if (fname==NULL) {
        this->output_error = FBXDATA_ERR_OPEN;
        PRINT_MESG("FBXData::outputFile: ERROR: file name is NULL.\n");
        return false;
    }
    if (!this->data_error) this->output_error = FBXDATA_ERR_NONE;

    if (!this->data_error && !this->affine_done) this->execAffineTrans();      // 失敗した場合は data_error を設定する
    if (this->data_error) {
        if (this->output_error==FBXDATA_ERR_NONE) this->output_error = FBXDATA_ERR_DATA;
        PRINT_MESG("FBXData::outputFile: ERROR: %s. file is not output. (%s)\n", _fbx_error_string(this->output_error), fname);
        return false;
    }

    size_t num_facet = 0;
    for (size_t i=0; i<this->shells.size(); i++) num_facet += this->shells[i].facets.size();
    if (num_facet==0) {
        PRINT_MESG("FBXData::outputFile: WARNING: no geometry data. file is not output. (%s)\n", fname);
        return true;
    }

    std::string fbx_path, dir_path;
    try {
        FBX_TEST_POINT(30);
        if (!_fbx_output_path(fname, out_dirn, fbx_path, dir_path)) throw std::bad_alloc();
    }
    catch (std::exception&) {
        this->output_error = FBXDATA_ERR_MEMORY;
        PRINT_MESG("FBXData::outputFile: ERROR: %s. (%s)\n", _fbx_error_string(this->output_error), fname);
        return false;
    }

    bool  ret = false;
    char* tmp_path = NULL;
    FILE* fp = create_temp_file(dir_path.c_str(), 16, &tmp_path);  // POSIX では 0600 (書き込み中に他のユーザーは読み書きできない)
    if (fp==NULL) {
        this->output_error = FBXDATA_ERR_OPEN;
    }
    else {
        FBX_TEST_TMP_MODE(0, fp);
        ret = this->output_fbx(fp, tex_dirn);                   // 失敗した場合は output_error を設定する
        if (ret && (fflush(fp)!=0 || ferror(fp))) {
            this->output_error = FBXDATA_ERR_WRITE;
            ret = false;
        }
        FBX_TEST_TMP_MODE(1, fp);
        if (ret && !_fbx_keep_file_mode(fp, fbx_path.c_str())) {   // 既存のファイルの許可属性を引き継ぐ（置き換える直前）
            this->output_error = FBXDATA_ERR_RENAME;
            PRINT_MESG("FBXData::outputFile: ERROR: cannot set the file mode of the temporary file. (%s)\n", tmp_path);
            ret = false;
        }
        if (fclose(fp)!=0 && ret) {
            this->output_error = FBXDATA_ERR_CLOSE;
            ret = false;
        }
        if (ret && (FBX_TEST_FAIL(41) || _fbx_replace_file(tmp_path, fbx_path.c_str())!=0)) {
            this->output_error = FBXDATA_ERR_RENAME;
            ret = false;
        }
        if (!ret && remove(tmp_path)!=0) {                      // 自分で作った一時ファイルだけを削除する
            PRINT_MESG("FBXData::outputFile: WARNING: failed to remove the temporary file %s\n", tmp_path);
        }
        ::free(tmp_path);
    }
    if (!ret) {
        if (this->output_error==FBXDATA_ERR_NONE) this->output_error = FBXDATA_ERR_WRITE;
        PRINT_MESG("FBXData::outputFile: ERROR: %s! (%s)\n", _fbx_error_string(this->output_error), fbx_path.c_str());
    }
    return ret;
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
        this->data_error = true;
        if (this->output_error==FBXDATA_ERR_NONE) this->output_error = FBXDATA_ERR_DATA;
        return;
    }

    bool pushed = false;
    try {
        if (meshdata->affineTrans!=NULL && this->affineTrans==NULL) {
            this->setAffineTrans(*(meshdata->affineTrans));         // 最初の SHELL の変換 (OBJData と同じ)
        }

        // SHELL を追加する．形状は execAffineTrans() でワールド座標に変換する
        this->shells.push_back(FBXShellData());
        pushed = true;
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
            for (int i=0; i<facet->num_vertex; i++) {
                if (!std::isfinite(facet->vertex_value[i].x) || !std::isfinite(facet->vertex_value[i].y) || !std::isfinite(facet->vertex_value[i].z)) {
                    valid = false;
                    break;
                }
            }
            if (!valid) {
                PRINT_MESG("FBXData::addShell: WARNING: the facet has a vertex that is not finite. the facet is skipped.\n");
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
                snprintf(nm, sizeof(nm), "#MATERIAL_NONAME_%u_%u", (unsigned int)(this->shells.size()-1), (unsigned int)(shell.facets.size()-1));
                fd.material     = nm;
                fd.has_material = true;
            }
            // マテリアルの値は全ての FACET で保持する．同じマテリアルを定義する FACET (same_material でないもの) が
            // スキップされた場合も，同じ ID の他の FACET の値を使う（白いマテリアルにならないように）
            TextureParam texture = facet->material_param.texture;
            if (texture.isSetTexture() && texture.getName()!=NULL) {
                Buffer tex = make_Buffer_str(texture.getName());
                if (tex.buf==NULL) throw std::bad_alloc();
                try {
                    canonical_filename_Buffer(&tex, TRUE);      // C の関数 (例外は投げない．tex.buf の中を置き換える)
                    FBX_TEST_POINT(11);
                    fd.texture = (const char*)tex.buf;          // std::string への代入で例外が起きても tex を解放する
                }
                catch (...) {
                    free_Buffer(&tex);
                    throw;
                }
                free_Buffer(&tex);
            }
            for (int c=0; c<4; c++) {
                fd.color[c] = texture.getColor(c);
                if (!std::isfinite(fd.color[c])) fd.color[c] = 1.0;
            }
            fd.glow      = facet->material_param.getGlow();
            fd.shininess = facet->material_param.getShininess();
            if (!std::isfinite(fd.glow))      fd.glow = 0.0;
            if (!std::isfinite(fd.shininess)) fd.shininess = 0.0;
            int  mode    = texture.getAlphaMode();
            fd.tex_alpha = texture.hasAlphaChannel() && (mode==MATERIAL_ALPHA_BLENDING || mode==MATERIAL_ALPHA_MASKING);

            // 領域の確保と添字の計算の前に，要素数の上限を検査する (size_t が 32bit の環境と FBX の配列の上限)．
            // num_vertex, num_index は正 (上で検査済み)．FBX の 'd' 配列は (上限-13)/8 要素，'i' 配列は (上限-13)/4 要素まで
            size_t num  = (size_t)facet->num_vertex;
            size_t nidx = (size_t)facet->num_index;
            if (num>fd.vertex.max_size()/3 || num>fd.uvmap.max_size()/2 || nidx>fd.index.max_size() ||
                (unsigned long long)num>(_fbx_limit-13)/8/3 || (unsigned long long)nidx>(_fbx_limit-13)/4) {
                throw std::length_error("FBXData::addShell: too many vertices");
            }
            FBX_TEST_POINT(10);
            fd.vertex.resize(num*3);
            fd.normal.resize(num*3);
            fd.uvmap.resize (num*2);
            for (size_t i=0; i<num; i++) {
                fd.vertex[i*3]   = facet->vertex_value[i].x;
                fd.vertex[i*3+1] = facet->vertex_value[i].y;
                fd.vertex[i*3+2] = facet->vertex_value[i].z;
                Vector<double> nv(0.0, 0.0, 0.0);                   // 法線が無い場合は execAffineTrans() で面の法線にする
                if (facet->normal_value!=NULL) nv = facet->normal_value[i];
                fd.normal[i*3]   = nv.x;
                fd.normal[i*3+1] = nv.y;
                fd.normal[i*3+2] = nv.z;
                double u = facet->texcrd_value[i].u;
                double v = facet->texcrd_value[i].v;
                fd.uvmap[i*2]    = std::isfinite(u) ? u : 0.0;      // 有限でない UV は 0 にする
                fd.uvmap[i*2+1]  = std::isfinite(v) ? v : 0.0;
            }
            fd.index.assign(facet->data_index, facet->data_index + nidx);

            facet = facet->next;
        }
        if (shell.facets.empty()) {         // 形状の無い SHELL は追加しない
            freeAffineTrans(shell.affine);
            this->shells.pop_back();
        }
    }
    catch (std::exception& e) {
        // メモリ不足や要素数の上限の超過．追加中の SHELL を取り除き，outputFile() で失敗を返す
        if (pushed && !this->shells.empty()) {
            freeAffineTrans(this->shells.back().affine);
            this->shells.pop_back();
        }
        this->data_error = true;
        if (this->output_error==FBXDATA_ERR_NONE) {
            this->output_error = (dynamic_cast<std::length_error*>(&e)!=NULL) ? FBXDATA_ERR_SIZE : FBXDATA_ERR_MEMORY;
        }
        PRINT_MESG("FBXData::addShell: ERROR: %s. the shell is skipped.\n", _fbx_error_string(this->output_error));
        return;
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
static bool  _fbx_normal_trans(AffineTrans<double>* affine, const Vector<double>& cof, Vector<double>& vn)

法線を変換して正規化する．線形部分 A = R*S (R: 回転，S: 拡大縮小) に対して R*cof を作用させる．
cof は _fbx_cofactor_scale() の値で，S の余因子 diag(sy*sz, sx*sz, sx*sy) に det(S) の符号を掛けたもの．S が正則なら
S^-1 の正の定数倍なので，法線の正しい変換 A^-T と同じ向きになり，拡大縮小率に 0 があっても定義できる．
det(S)<0（鏡映）の場合は，execAffineTrans() で三角形の頂点の順番を逆にして，面の向きと法線を一致させる．
affine が NULL の場合は正規化だけを行う．

@retval true  変換した法線 (長さ 1)
@retval false 有効な法線が得られない (vn は (0,0,0))
*/
static bool  _fbx_normal_trans(AffineTrans<double>* affine, const Vector<double>& cof, Vector<double>& vn)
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


/// 頂点 i の法線が有効か（_fbx_normal_trans() の後は，無効な法線は (0,0,0)，有効な法線は長さ 1）
static inline bool  _fbx_has_normal(const FBXFacetData& fd, size_t i)
{
    return fd.normal[i*3]!=0.0 || fd.normal[i*3+1]!=0.0 || fd.normal[i*3+2]!=0.0;
}


/// 法線の変換に使う，拡大縮小の余因子 (sy*sz, sx*sz, sx*sy) に det(S) の符号を掛け，最大成分の絶対値で割ったもの．
/// 全て 0 または有限でない場合は (0,0,0)．mirror には det(S)<0（鏡映）かを返す
static Vector<double>  _fbx_cofactor_scale(AffineTrans<double>* affine, bool& mirror)
{
    mirror = false;
    if (affine==NULL) return Vector<double>(1.0, 1.0, 1.0);
    Vector<double> s = affine->getScale();
    Vector<double> c(s.y*s.z, s.x*s.z, s.x*s.y);
    double m = fabs(c.x);
    if (fabs(c.y)>m) m = fabs(c.y);
    if (fabs(c.z)>m) m = fabs(c.z);
    if (!std::isfinite(m) || m<=0.0 || !std::isfinite(c.x) || !std::isfinite(c.y) || !std::isfinite(c.z)) return Vector<double>(0.0, 0.0, 0.0);
    int neg = (s.x<0.0) + (s.y<0.0) + (s.z<0.0);
    if (neg%2==1 && s.x!=0.0 && s.y!=0.0 && s.z!=0.0) {
        mirror = true;
        m = -m;
    }
    return Vector<double>(c.x/m, c.y/m, c.z/m);
}


/**
Vector<double>  FBXData::execAffineTrans(void)

FBXデータの 原点縮退変換を行う．
no_offset が trueの場合，データの中心を原点に戻し，実際の位置をオフセットで返す．

- 頂点に SHELL の変換を焼き込む．法線は _fbx_normal_trans() で変換する（平行移動は適用しない）．
  鏡映 (det(S)<0) の場合は三角形の頂点の順番を逆にする（glTF の読み込み側と同じく，面の表を法線の側にする）．
- 有効な法線が無い頂点は，その頂点を含む最初の退化していない三角形の面の法線にする．それも無い場合は (0,0,1)．
- 変換後の頂点が有限でない (UE 用の 100倍も含む) FACET は取り除く．FACET が無くなった SHELL も取り除く．
- 途中で例外 (メモリ不足等) が起きた場合は，データが途中まで変換されているので，data_error と output_error を設定して
  (0,0,0) を返す．その後の outputFile() は失敗を返し，途中まで変換したデータを出力しない．execAffineTrans() を再び
  呼んでも変換しない (二重の変換をしない)．affine_done は正常に終わった場合だけ true になる．
- data_error が既に設定されている場合は何もしない．

@return no_offset が true の場合は中心の位置 (オフセット)．それ以外と失敗した場合は (0,0,0)
*/
Vector<double>  FBXData::execAffineTrans(void)
{
    Vector<double> center(0.0, 0.0, 0.0);
    if (this->affine_done || this->data_error) return center;

    try {
        center = this->exec_affine_trans();
    }
    catch (std::exception& e) {
        this->data_error = true;
        this->output_error = (dynamic_cast<std::length_error*>(&e)!=NULL) ? FBXDATA_ERR_SIZE : FBXDATA_ERR_MEMORY;
        PRINT_MESG("FBXData::execAffineTrans: ERROR: %s. the data are not output.\n", _fbx_error_string(this->output_error));
        return Vector<double>(0.0, 0.0, 0.0);
    }
    this->affine_done = true;
    return center;
}


/// execAffineTrans() の本体．例外は execAffineTrans() で受ける．
/// 有効な法線の有無は，法線が (0,0,0) かどうかで判定する (_fbx_normal_trans() は無効な法線を (0,0,0) にし，有効な法線は
/// 長さ 1 にする)．頂点毎の作業領域を確保しない．
Vector<double>  FBXData::exec_affine_trans(void)
{
    Vector<double> center(0.0, 0.0, 0.0);

    // OBJData と同じく，最初の SHELL の位置を中心にする
    if (this->no_offset && !this->shells.empty() && this->shells[0].affine!=NULL) {
        center = this->shells[0].affine->getShift();
    }

    for (size_t s=0; s<this->shells.size(); s++) {
        FBXShellData& shell = this->shells[s];
        AffineTrans<double>* affine = shell.affine;
        bool mirror = false;
        Vector<double> cof = _fbx_cofactor_scale(affine, mirror);
        size_t f = 0;
        while (f<shell.facets.size()) {
            FBXFacetData& fd = shell.facets[f];
            size_t num = fd.vertex.size()/3;
            bool finite = true;
            FBX_TEST_POINT(20);
            for (size_t i=0; i<num; i++) {
                Vector<double> vv(fd.vertex[i*3], fd.vertex[i*3+1], fd.vertex[i*3+2]);
                Vector<double> vn(fd.normal[i*3], fd.normal[i*3+1], fd.normal[i*3+2]);
                if (affine!=NULL) vv = affine->execTrans(vv);
                vv = vv - center;
                if (!std::isfinite(vv.x*100.0) || !std::isfinite(vv.y*100.0) || !std::isfinite(vv.z*100.0)) finite = false;
                _fbx_normal_trans(affine, cof, vn);                 // 無効な法線は (0,0,0) になる
                fd.vertex[i*3] = vv.x; fd.vertex[i*3+1] = vv.y; fd.vertex[i*3+2] = vv.z;
                fd.normal[i*3] = vn.x; fd.normal[i*3+1] = vn.y; fd.normal[i*3+2] = vn.z;
            }
            if (!finite) {
                PRINT_MESG("FBXData::execAffineTrans: WARNING: the transformed facet has a vertex that is not finite. the facet is skipped.\n");
                shell.facets.erase(shell.facets.begin() + f);
                continue;
            }
            if (mirror) {
                for (size_t i=0; i+2<fd.index.size(); i+=3) { int t = fd.index[i+1]; fd.index[i+1] = fd.index[i+2]; fd.index[i+2] = t;}
            }
            // 有効な法線が無い頂点は面の法線にする（インデックスは addShell() で検査済み）
            for (size_t i=0; i+2<fd.index.size(); i+=3) {
                size_t v[3] = {(size_t)fd.index[i], (size_t)fd.index[i+1], (size_t)fd.index[i+2]};
                if (_fbx_has_normal(fd, v[0]) && _fbx_has_normal(fd, v[1]) && _fbx_has_normal(fd, v[2])) continue;
                Vector<double> p0(fd.vertex[v[0]*3], fd.vertex[v[0]*3+1], fd.vertex[v[0]*3+2]);
                Vector<double> e1 = Vector<double>(fd.vertex[v[1]*3], fd.vertex[v[1]*3+1], fd.vertex[v[1]*3+2]) - p0;
                Vector<double> e2 = Vector<double>(fd.vertex[v[2]*3], fd.vertex[v[2]*3+1], fd.vertex[v[2]*3+2]) - p0;
                Vector<double> fn = e1^e2;
                double l1 = sqrt(e1.x*e1.x + e1.y*e1.y + e1.z*e1.z);
                double l2 = sqrt(e2.x*e2.x + e2.y*e2.y + e2.z*e2.z);
                double ln = sqrt(fn.x*fn.x + fn.y*fn.y + fn.z*fn.z);
                if (!std::isfinite(ln) || !(ln>Zero_Eps*l1*l2) || ln<=0.0) continue;   // 退化した三角形
                fn = fn/ln;
                for (int k=0; k<3; k++) {
                    if (_fbx_has_normal(fd, v[k])) continue;
                    fd.normal[v[k]*3] = fn.x; fd.normal[v[k]*3+1] = fn.y; fd.normal[v[k]*3+2] = fn.z;
                }
            }
            for (size_t i=0; i<num; i++) {
                if (!_fbx_has_normal(fd, i)) { fd.normal[i*3] = 0.0; fd.normal[i*3+1] = 0.0; fd.normal[i*3+2] = 1.0;}
            }
            f++;
        }
        freeAffineTrans(shell.affine);
    }

    // FACET が無くなった SHELL を取り除く
    size_t s = 0;
    while (s<this->shells.size()) {
        if (this->shells[s].facets.empty()) this->shells.erase(this->shells.begin() + s);
        else s++;
    }
    return center;
}


///////////////////////////////////////////////////////////////////////////////////////////////////
// FBX バイナリ形式の書き出し
//
// ノード: EndOffset(uint32) NumProperties(uint32) PropertyListLen(uint32) NameLen(uint8) Name Properties 子ノード [NULL レコード]
// プロパティ: 型の文字 + 値（リトルエンディアン）．'I' int32, 'L' int64, 'D' double, 'C' bool, 'S' 文字列, 'R' バイト列,
//             'd' double の配列, 'i' int32 の配列
// 配列: ArrayLength(uint32) Encoding(uint32, 0: 圧縮無し) CompressedLength(uint32) データ
// ノードのリストは 13 バイトの NULL レコード（全て 0）で終わる．
//
// FBX 7.4 では EndOffset 等が 32bit なので，ファイル全体が 4GB 未満でなければならない．各フィールドの上限は値を追加する前に
// 検査し，越える場合はノードを無効 (ok = false) にする．ノードの木はプロパティだけを符号化して保持し，ファイルには
// 大きさを計算してから直接書き出す（ファイル全体の複製をメモリに作らない）．
//

namespace {

static void  _fbx_put_u8 (std::string& o, unsigned char v) { o.push_back((char)v);}
static void  _fbx_put_u32(std::string& o, unsigned int v)  { for (int i=0; i<4; i++) o.push_back((char)((v>>(8*i))&0xff));}
static void  _fbx_put_u64(std::string& o, unsigned long long v) { for (int i=0; i<8; i++) o.push_back((char)((v>>(8*i))&0xff));}
static void  _fbx_put_dbl(std::string& o, double v) { unsigned long long u; memcpy(&u, &v, 8); _fbx_put_u64(o, u);}


class  FBXNode
{
public:
    std::string name;
    std::string props;                  ///< 符号化したプロパティの列
    unsigned int num_props;
    bool         ok;                    ///< false: 上限を越えた（このノードを含むファイルは出力しない）
    std::list<FBXNode> children;        ///< std::list なので，子を追加しても既存の子への参照は無効にならない

    FBXNode(const char* n="") : name(n), num_props(0), ok(true) { if (name.size()>255) ok = false;}   // 名前の長さは 1バイト

    FBXNode& add(const char* n) { children.push_back(FBXNode(n)); return children.back();}

    /// プロパティを 1つ (bytes バイト) 追加できるか．できない場合は ok = false
    bool  room(unsigned long long bytes) {
        if (!ok) return false;
        if (num_props>=0xffffffffU || bytes>_fbx_limit || (unsigned long long)props.size()>_fbx_limit-bytes) { ok = false; return false;}
        return true;
    }

    FBXNode& I(int v)       { if (room(5)) { props.push_back('I'); _fbx_put_u32(props, (unsigned int)v); num_props++;} return *this;}
    FBXNode& L(long long v) { if (room(9)) { props.push_back('L'); _fbx_put_u64(props, (unsigned long long)v); num_props++;} return *this;}
    FBXNode& D(double v)    { if (room(9)) { props.push_back('D'); _fbx_put_dbl(props, v); num_props++;} return *this;}
    FBXNode& C(bool v)      { if (room(2)) { props.push_back('C'); _fbx_put_u8(props, v ? 1 : 0); num_props++;} return *this;}
    FBXNode& S(const std::string& v) { return raw('S', v.data(), v.size());}
    FBXNode& R(const char* v, size_t len) { return raw('R', v, len);}

    FBXNode& raw(char type, const char* v, size_t len) {
        if ((unsigned long long)len>_fbx_limit-5) { ok = false; return *this;}
        if (room(5 + (unsigned long long)len)) {
            props.push_back(type); _fbx_put_u32(props, (unsigned int)len); props.append(v, len); num_props++;
        }
        return *this;
    }
    FBXNode& Darray(const std::vector<double>& v) {
        unsigned long long n = v.size();
        if (n>(_fbx_limit-13)/8) { ok = false; return *this;}
        if (room(13 + n*8)) {
            props.push_back('d'); _fbx_put_u32(props, (unsigned int)n); _fbx_put_u32(props, 0); _fbx_put_u32(props, (unsigned int)(n*8));
            for (size_t i=0; i<v.size(); i++) _fbx_put_dbl(props, v[i]);
            num_props++;
        }
        return *this;
    }
    FBXNode& Iarray(const std::vector<int>& v) {
        unsigned long long n = v.size();
        if (n>(_fbx_limit-13)/4) { ok = false; return *this;}
        if (room(13 + n*4)) {
            props.push_back('i'); _fbx_put_u32(props, (unsigned int)n); _fbx_put_u32(props, 0); _fbx_put_u32(props, (unsigned int)(n*4));
            for (size_t i=0; i<v.size(); i++) _fbx_put_u32(props, (unsigned int)v[i]);
            num_props++;
        }
        return *this;
    }

    // Properties70 の P ノード
    FBXNode& P(const char* pn, const char* type, const char* label, const char* flags) {
        FBXNode& p = add("P"); p.S(pn).S(type).S(label).S(flags); return p;
    }

    /// このノードと子孫が全て有効か
    bool  valid(void) const {
        if (!ok) return false;
        for (std::list<FBXNode>::const_iterator it=children.begin(); it!=children.end(); ++it) if (!it->valid()) return false;
        return true;
    }

    /// 子ノードがある場合と，プロパティも子ノードも無い（最後でない）ノードは NULL レコードで終える
    bool  has_null(bool is_last) const { return !children.empty() || (num_props==0 && !is_last);}

    /// 書き出す大きさ（バイト）．_fbx_limit を越えたら _fbx_limit+1 で打ち切る
    unsigned long long  size(bool is_last) const {
        unsigned long long sz = 13 + (unsigned long long)name.size() + (unsigned long long)props.size();
        size_t n = 0;
        for (std::list<FBXNode>::const_iterator it=children.begin(); it!=children.end(); ++it) {
            n++;
            sz += it->size(n==children.size());
            if (sz>_fbx_limit) return _fbx_limit + 1;
        }
        if (has_null(is_last)) sz += 13;
        if (sz>_fbx_limit) return _fbx_limit + 1;
        return sz;
    }

    /// start: ファイルでのこのノードの位置．大きさは呼出し側で検査済みであること．書き込みに失敗したら false
    bool  write(FILE* fp, unsigned long long start, bool is_last) const {
        unsigned long long end = start + size(is_last);
        if (end>_fbx_limit) return false;
        std::string head;
        _fbx_put_u32(head, (unsigned int)end);
        _fbx_put_u32(head, num_props);
        _fbx_put_u32(head, (unsigned int)props.size());
        _fbx_put_u8 (head, (unsigned char)name.size());
        head.append(name);
        if (fwrite(head.data(), 1, head.size(), fp)!=head.size()) return false;
        if (!props.empty() && fwrite(props.data(), 1, props.size(), fp)!=props.size()) return false;
        unsigned long long pos = start + head.size() + props.size();
        size_t n = 0;
        for (std::list<FBXNode>::const_iterator it=children.begin(); it!=children.end(); ++it) {
            n++;
            bool last = (n==children.size());
            if (!it->write(fp, pos, last)) return false;
            pos += it->size(last);
        }
        if (has_null(is_last)) {
            static const char zero[13] = {0};
            if (fwrite(zero, 1, 13, fp)!=13) return false;
        }
        return true;
    }
};


// FBX のマテリアルとして同じ値か（色等は 1/255 未満の違いを同じとする．oarconv の ID は 1/255 単位の値を含む）
static bool  _fbx_same_material(const FBXFacetData& a, const FBXFacetData& b)
{
    const double eps = 1.0/255.0;
    if (a.texture!=b.texture || a.tex_alpha!=b.tex_alpha) return false;
    for (int c=0; c<4; c++) if (!(fabs(a.color[c]-b.color[c])<eps)) return false;
    if (!(fabs(a.glow-b.glow)<eps) || !(fabs(a.shininess-b.shininess)<eps)) return false;
    return true;
}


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

- データの大きさは，ノードを作る前に見積もり，ノードを作った後に正確に検査する．上限を越える場合は何も書き込まない．

@retval true   成功
@retval false  失敗．output_error に理由（FBXDATA_ERR_SIZE: 上限超過，FBXDATA_ERR_MEMORY: メモリ不足，FBXDATA_ERR_WRITE: 書き込みエラー）
*/
bool  FBXData::output_fbx(FILE* fp, const char* tex_dirn)
{
    if (fp==NULL) {
        this->output_error = FBXDATA_ERR_WRITE;
        return false;
    }
  try {
    // 大きさの見積もり．配列のデータだけの大きさ（実際のファイルの大きさより小さい）が上限 (FBX 7.4 は 4GB) を越える場合は，
    // 領域を確保する前に中止する．正確な大きさはノードを作った後に検査する
    unsigned long long estimate = 0;
    for (size_t s=0; s<this->shells.size(); s++) {
        for (size_t f=0; f<this->shells[s].facets.size(); f++) {
            const FBXFacetData& fd = this->shells[s].facets[f];
            unsigned long long nv = fd.vertex.size()/3;
            unsigned long long ni = fd.index.size();
            // Vertices 24, UV 16 (頂点毎)，PolygonVertexIndex 4, Normals 24, UVIndex 4 (三角形の頂点毎)，Materials 4 (三角形毎)
            estimate += nv*40 + ni*32 + (ni/3)*4;
            if (estimate>_fbx_limit) {
                this->output_error = FBXDATA_ERR_SIZE;
                return false;
            }
        }
    }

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
    std::map<std::string, long long> mat_ids;           // マテリアル名 → オブジェクト ID
    std::map<std::string, const FBXFacetData*> mat_def; // マテリアル名 → 値を持つ FACET
    std::map<std::string, long long> tex_ids;           // テクスチャのファイル名 → Texture の ID
    std::map<std::string, long long> vid_ids;           // テクスチャのファイル名 → Video の ID
    std::vector<std::string> mat_order, tex_order;
    std::map<std::string, std::vector<std::string> > id_names;      // マテリアル ID → そのマテリアル名（値の違うもの）
    std::vector<std::vector<std::string> > facet_mat(this->shells.size());   // FACET 毎のマテリアル名

    // マテリアル名は通常はマテリアル ID．同じ ID で値（テクスチャ，色，発光，輝き，アルファ）の違う FACET がある場合は，
    // 2つ目以降を "ID_2" 等の別のマテリアルにする（oarconv の ID は値を含むので，通常は分かれない）
    for (size_t s=0; s<this->shells.size(); s++) {
        for (size_t f=0; f<this->shells[s].facets.size(); f++) {
            const FBXFacetData& fd = this->shells[s].facets[f];
            std::vector<std::string>& names = id_names[fd.material];
            std::string mname;
            for (size_t k=0; k<names.size(); k++) {
                if (_fbx_same_material(*mat_def[names[k]], fd)) { mname = names[k]; break;}
            }
            if (mname.empty()) {
                mname = fd.material;
                int num = (int)names.size() + 1;
                while (mat_ids.find(mname)!=mat_ids.end()) {
                    char sfx[32];
                    snprintf(sfx, sizeof(sfx), "_%d", num++);
                    mname = fd.material + sfx;
                }
                names.push_back(mname);
                mat_ids[mname] = next_id++;
                mat_order.push_back(mname);
                mat_def[mname] = &fd;
            }
            else if (fd.has_material && !mat_def[mname]->has_material) {
                mat_def[mname] = &fd;                   // same_material でない FACET の値を優先する（値は同じ）
            }
            facet_mat[s].push_back(mname);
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
        root.add("FileId").R(file_id, 16);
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

    // Definitions（個数は見積もりで 4GB 未満に制限されているが，int に収まることを確認する）
    long long num_shell = (long long)this->shells.size();
    long long num_mat   = (long long)mat_order.size();
    long long num_tex   = (long long)tex_order.size();
    long long num_all   = 1 + num_shell*2 + num_mat + num_tex*2;
    if (num_all>0x7fffffffLL) {
        this->output_error = FBXDATA_ERR_SIZE;
        return false;
    }
    FBXNode& defs = root.add("Definitions");
    defs.add("Version").I(100);
    defs.add("Count").I((int)num_all);
    defs.add("ObjectType").S("GlobalSettings").add("Count").I(1);
    defs.add("ObjectType").S("Model").add("Count").I((int)num_shell);
    defs.add("ObjectType").S("Geometry").add("Count").I((int)num_shell);
    if (num_mat>0) defs.add("ObjectType").S("Material").add("Count").I((int)num_mat);
    if (num_tex>0) {
        defs.add("ObjectType").S("Texture").add("Count").I((int)num_tex);
        defs.add("ObjectType").S("Video").add("Count").I((int)num_tex);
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
        std::map<std::string, int> shell_mat_no;
        long long base = 0;                             // 頂点の通し番号（見積もりで 4GB/24 未満に制限されている）
        for (size_t f=0; f<shell.facets.size(); f++) {
            const FBXFacetData& fd = shell.facets[f];
            const std::string& fmat = facet_mat[s][f];
            int mat_no;
            std::map<std::string, int>::iterator mit = shell_mat_no.find(fmat);
            if (mit!=shell_mat_no.end()) mat_no = mit->second;
            else {
                mat_no = (int)shell_mats.size();
                shell_mat_no[fmat] = mat_no;
                shell_mats.push_back(fmat);
            }

            size_t num = fd.vertex.size()/3;
            for (size_t i=0; i<num; i++) {
                double x = fd.vertex[i*3], y = fd.vertex[i*3+1], z = fd.vertex[i*3+2];
                if (this->engine==JBXL_3D_ENGINE_UNITY) { double t = y; y = z; z = -t;}
                else if (this->engine==JBXL_3D_ENGINE_UE) { x *= 100.0; y *= 100.0; z *= 100.0;}
                vertex.push_back(x); vertex.push_back(y); vertex.push_back(z);
                uvmap.push_back(fd.uvmap[i*2]); uvmap.push_back(fd.uvmap[i*2+1]);
            }
            if (base + (long long)num>0x7fffffffLL) {
                this->output_error = FBXDATA_ERR_SIZE;
                return false;
            }
            for (size_t i=0; i+2<fd.index.size(); i+=3) {
                for (int k=0; k<3; k++) {
                    size_t idx = (size_t)fd.index[i+k];          // addShell() で 0 <= idx < 頂点数 を検査済み
                    int vno = (int)(base + (long long)idx);
                    pindex.push_back((k==2) ? ~vno : vno);      // 多角形の最後の頂点は (-index - 1)
                    uvindex.push_back(vno);
                    double nx = fd.normal[idx*3], ny = fd.normal[idx*3+1], nz = fd.normal[idx*3+2];
                    if (this->engine==JBXL_3D_ENGINE_UNITY) { double t = ny; ny = nz; nz = -t;}
                    normal.push_back(nx); normal.push_back(ny); normal.push_back(nz);
                }
                materials.push_back(mat_no);
            }
            base += (long long)num;
        }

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

    // Material（値は同じ ID の最初の FACET のもの．same_material でない FACET を優先する）
    for (size_t m=0; m<mat_order.size(); m++) {
        const std::string& mid = mat_order[m];
        std::map<std::string, const FBXFacetData*>::iterator it = mat_def.find(mid);
        const FBXFacetData* fd = (it!=mat_def.end()) ? it->second : NULL;
        double r = 1.0, g = 1.0, b = 1.0, a = 1.0, glow = 0.0, shine = 0.0;
        if (fd!=NULL) { r = fd->color[0]; g = fd->color[1]; b = fd->color[2]; a = fd->color[3]; glow = fd->glow; shine = fd->shininess;}
        if (!(a>=0.0)) a = 1.0;                         // NaN も 1 にする（addShell() で有限でない値は置き換え済み）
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

    // ファイルの書き出し．全体の大きさを先に計算して上限を確認する
    if (!root.valid()) {
        this->output_error = FBXDATA_ERR_SIZE;
        return false;
    }
    static const char magic[23] = {'K','a','y','d','a','r','a',' ','F','B','X',' ','B','i','n','a','r','y',' ',' ','\0','\x1a','\0'};
    unsigned long long total = 23 + 4;
    size_t n = 0;
    for (std::list<FBXNode>::const_iterator it=root.children.begin(); it!=root.children.end(); ++it) {
        n++;
        total += it->size(n==root.children.size());
        if (total>_fbx_limit) break;
    }
    total += 13;                                        // トップレベルのリストの終わり
    unsigned long long foot_pos = total + 16 + 4;
    unsigned long long pad = ((foot_pos + 15) & ~15ULL) - foot_pos;
    if (pad==0) pad = 16;
    unsigned long long file_size = foot_pos + pad + 4 + 120 + 16;
    if (total>_fbx_limit || file_size>_fbx_limit) {
        this->output_error = FBXDATA_ERR_SIZE;
        return false;
    }

    std::string head(magic, 23);
    _fbx_put_u32(head, FBXDATATOOL_VERSION);
    bool ok = (fwrite(head.data(), 1, head.size(), fp)==head.size());
    unsigned long long pos = head.size();
    n = 0;
    for (std::list<FBXNode>::const_iterator it=root.children.begin(); ok && it!=root.children.end(); ++it) {
        n++;
        bool last = (n==root.children.size());
        ok = it->write(fp, pos, last);
        pos += it->size(last);
    }

    // フッタ
    static const char foot_id[16]  = {'\xfa','\xbc','\xab','\x09','\xd0','\xc8','\xd4','\x66','\xb1','\x76','\xfb','\x83','\x1c','\xf7','\x26','\x7e'};
    static const char foot_end[16] = {'\xf8','\x5a','\x8c','\x6a','\xde','\xf5','\xd9','\x7e','\xec','\xe9','\x0c','\xe3','\x75','\x8f','\x29','\x0b'};
    if (ok) {
        std::string foot(13, '\0');
        foot.append(foot_id, 16);
        foot.append(4, '\0');
        foot.append((size_t)pad, '\0');
        _fbx_put_u32(foot, FBXDATATOOL_VERSION);
        foot.append(120, '\0');
        foot.append(foot_end, 16);
        ok = (fwrite(foot.data(), 1, foot.size(), fp)==foot.size());
    }
    if (!ok) {
        this->output_error = FBXDATA_ERR_WRITE;
        return false;
    }
    return true;
  }
  catch (std::bad_alloc&) {
    this->output_error = FBXDATA_ERR_MEMORY;
    return false;
  }
  catch (std::length_error&) {
    this->output_error = FBXDATA_ERR_SIZE;
    return false;
  }
}

