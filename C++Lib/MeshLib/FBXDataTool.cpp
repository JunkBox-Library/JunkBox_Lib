/**
@brief    メッシュデータを FBX 7.4 のバイナリ形式で出力するクラス FBXData の実装
@file     FBXDataTool.cpp
@author   Fumi.Iseki (C)

FBX のノードの組み立てと書き出しを自前で行う．複数のメッシュの骨格の統合も行う．
*/

#include  "FBXDataTool.h"

#include  <map>
#include  <algorithm>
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
// 場所: 10 addShell() の領域の確保，11 テクスチャ名，12 スキンの重み，13 重みの作業領域，14 スケルトンの統合，15 重みの補完の複製，
//       20 execAffineTrans()，30 出力ファイル，
//       31 スケルトンの出力，
//       40 許可属性の引き継ぎ (FBX_TEST_FAIL)，41 ファイルの置き換え (FBX_TEST_FAIL)
static int  _fbx_test_point = 0;
static int  _fbx_test_count = 0;
static int  _fbx_test_kind  = 0;
#define  FBX_TEST_POINT(n)  do { if (_fbx_test_point==(n) && _fbx_test_count>0 && --_fbx_test_count==0) { \
                                _fbx_test_point = 0; if (_fbx_test_kind==1) throw std::length_error("test"); throw std::bad_alloc(); } } while(0)
// 例外ではなく失敗 (true) を返す注入（システムコールの失敗の代わり）
#define  FBX_TEST_FAIL(n)   (_fbx_test_point==(n) && _fbx_test_count>0 && --_fbx_test_count==0 && (_fbx_test_point = 0, true))
// 一時ファイルの書き込み中の許可属性の記録 (fstat()．POSIX のみ)．[0]: 作成直後，[1]: 書き込み完了後 (許可属性の引き継ぎの直前)．取得できない場合は -1
static int  _fbx_test_tmp_mode[2] = {-1, -1};
// 重みの作業領域 (FBXWeightFacets::fill()) の大きさ (バイト．一時的な FACET，頂点毎の ArrayParam，要素)．確保しなかった場合は 0．
// 確保の時点で加算し，正常に終わった場合は補完した頂点の複製を含めて数え直す
static unsigned long long  _fbx_test_wwork_bytes = 0;
static unsigned long long  _fbx_test_fill_total  = 0;    // FBXWeightFacets::fill() の補完後の重みの総数 (複製の前に計算した値)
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
    this->skeletons.clear();
    this->joints_templates.clear();
    this->joints_template_no = -1;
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
    this->skeletons.clear();
    this->joints_templates.clear();
    this->joints_template_no = -1;
    this->has_joints  = false;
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


/**
static int  _fbx_replaceable(const char* path)

出力先 path が無いか，置き換えてよい種類 (通常のファイル，又はシンボリックリンク．リンク自体を置き換える) かを調べる．
ディレクトリ，FIFO，ソケット，デバイス等は置き換えない．書き込みが許可されていない既存の通常のファイル (POSIX は
access(W_OK) が EACCES．Windows は読み取り専用の属性) も，他の形式 (SafeOutputFile) と同じく置き換えない．
POSIX は lstat()，Windows は GetFileAttributesA()．

@retval  0  置き換えてよい (又は無い)
@retval -1  置き換えない種類 (ディレクトリ，FIFO 等)，又は調べられない
@retval -2  書き込みが許可されていないファイル
*/
static int  _fbx_replaceable(const char* path)
{
#ifdef WIN32
    DWORD attr = GetFileAttributesA(path);
    if (attr==INVALID_FILE_ATTRIBUTES) {
        DWORD err = GetLastError();
        return (err==ERROR_FILE_NOT_FOUND || err==ERROR_PATH_NOT_FOUND) ? 0 : -1;
    }
    if (attr & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_DEVICE)) return -1;
    if (attr & FILE_ATTRIBUTE_READONLY) return -2;
    return 0;
#else
    struct stat st;
    if (lstat(path, &st)!=0) return (errno==ENOENT) ? 0 : -1;
    if (S_ISLNK(st.st_mode)) return 0;
    if (!S_ISREG(st.st_mode)) return -1;
    if (access(path, W_OK)!=0 && errno==EACCES) return -2;
    return 0;
#endif
}


/**
static int  _fbx_replace_file(const char* src, const char* dst)

ファイル src (出力の一時ファイル) の名前を dst に変える．dst が既にあれば置き換える．置き換えに失敗した場合は，
src も dst も削除しない（呼出し側が自分で作った src だけを削除する）．dst が置き換えないファイル (_fbx_replaceable()) の場合は失敗する．

<ul>
<li>POSIX: rename()．同じディレクトリ内の名前の変更で，dst が既にあれば置き換える．</li>
<li>Windows: rename() は dst が存在すると失敗するので，MoveFileExA(MOVEFILE_REPLACE_EXISTING) を使う（JunkBox_Libpp の
  gz_tool.cpp の replace_file() と同じ API）．同じディレクトリ内なので MOVEFILE_COPY_ALLOWED は付けない（コピーと削除に
  ならないように）．MOVEFILE_WRITE_THROUGH は移動が終わるまで戻らないようにする．事前に dst を削除しない．
  パスは ANSI 文字列 (fopen() 等と同じ) なので A 版を明示する．</li>
</ul>

@retval 0  成功
@retval -1 失敗
*/
static int  _fbx_replace_file(const char* src, const char* dst)
{
    if (_fbx_replaceable(dst)!=0) return -1;    // 確定の直前にも，置き換えないファイルになっていないか調べる
#ifdef WIN32
    return MoveFileExA(src, dst, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) ? 0 : -1;
#else
    return rename(src, dst)==0 ? 0 : -1;
#endif
}


/**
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
    // 拡張子を .fbx にする (change_file_extension_Buffer() と同じ: '/' と '\\' より後の最後の '.' 以降を置き換える)
    size_t pos = path.find_last_of("./\\");
    if (pos!=std::string::npos && path[pos]=='.') path.erase(pos);
    path += ".fbx";

    // 一時ファイルを作るディレクトリ: POSIX では '/' だけが区切り ('\\' は通常のファイル名の文字)．Windows では '/' と '\\'
#ifdef WIN32
    size_t sep = path.find_last_of("/\\");
#else
    size_t sep = path.find_last_of('/');
#endif
    if (sep==std::string::npos) dirn = "";
    else dirn = path.substr(0, sep + 1);
    return true;
}


/**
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
既存の出力ファイルは削除も変更もしない．出力ファイルのパスがディレクトリ，FIFO，ソケット，デバイス等の場合は置き換えずに
失敗する (FBXDATA_ERR_OPEN．確定の直前にも調べる)．同じ出力ファイルを複数のプロセスが同時に書く場合は，それぞれの一時ファイルに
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

    int rpl = _fbx_replaceable(fbx_path.c_str());   // ディレクトリ，FIFO 等と，書き込みが許可されていないファイルは置き換えない
    if (rpl!=0) {
        this->output_error = FBXDATA_ERR_OPEN;
        if (rpl==-2) PRINT_MESG("FBXData::outputFile: ERROR: %s is not writable. not replaced.\n", fbx_path.c_str());
        else         PRINT_MESG("FBXData::outputFile: ERROR: %s is not a regular file. not replaced.\n", fbx_path.c_str());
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
// スキン（ジョイント）の補助関数
//
// 行列は double m[4][4] (m[行][列]．列ベクトルに左から掛ける)．GLTFDataTool と同じく，せん断を含む行列 (llmesh の
// inverse_bind など) を正確に扱うために，AffineTrans の成分を経由せずに行列のまま計算する．
// スケルトンの統合とボディの歪みの補正は GLTFData::registerSkinJoints() と同じ方法（同じ閾値）で行う．

namespace {

#define  FBX_JOINT_EPS      1.0e-3      ///< SHELL 間でジョイントの行列が一致するとみなす誤差（JBXL_GLTF_JOINT_EPS と同じ）
#define  FBX_SIMILAR_EPS    1.0e-2      ///< 相似変換とみなす相対誤差（JBXL_GLTF_SIMILAR_EPS と同じ）


static void  _fbx_mtx_identity(double m[4][4])
{
    for (int i=0; i<4; i++) for (int j=0; j<4; j++) m[i][j] = (i==j) ? 1.0 : 0.0;
}


static void  _fbx_mtx_mul(const double a[4][4], const double b[4][4], double c[4][4])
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


/// 有限の値で，最後の行が (0,0,0,1) か（アフィン変換の行列か）
static bool  _fbx_mtx_affine(const double m[4][4])
{
    for (int i=0; i<4; i++) for (int j=0; j<4; j++) if (!std::isfinite(m[i][j])) return false;
    return m[3][0]==0.0 && m[3][1]==0.0 && m[3][2]==0.0 && m[3][3]==1.0;
}


/// 部分ピボット選択付きの Gauss-Jordan 法（GLTFDataTool の _inv_matrix4() と同じ）．特異な場合 (ピボットの絶対値が JBXL_EPS 未満)，
/// 入力，演算の途中，結果のいずれかに有限でない値がある場合は false (inv は変更しない)．
/// 途中の桁あふれ (Inf) は後の除算で有限に戻ることがあるので，結果だけでなく途中も検査する．
static bool  _fbx_mtx_inv(const double m[4][4], double inv[4][4])
{
    for (int i=0; i<4; i++) for (int j=0; j<4; j++) if (!std::isfinite(m[i][j])) return false;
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
        if (!(fabs(a[p][c])>=JBXL_EPS)) return false;           // NaN も特異とする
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


/// AffineTrans の行列 (element()) をそのまま取り出す．行列で設定される inverse_bind, bind_shape に使う．アフィン変換の行列でなければ false．
/// エラー状態 (行列を確保できず，要素が失われている) の場合も false
static bool  _fbx_get_element_matrix(AffineTrans<double>& a, double m[4][4])
{
    if (a.is_error()) return false;     // 行列を確保できなかった (要素が失われている)
    for (int i=0; i<4; i++) {
        for (int j=0; j<4; j++) m[i][j] = a.element(i+1, j+1);
    }
    return _fbx_mtx_affine(m);
}


/// SHELL の変換の行列．静的な SHELL の頂点の変換 (execTrans()) と同じ変換になるように，基底ベクトルの変換から作る．NULL は単位行列
static void  _fbx_get_trans_matrix(AffineTrans<double>* a, double m[4][4])
{
    _fbx_mtx_identity(m);
    if (a==NULL) return;
    Vector<double> o = a->execTrans(Vector<double>(0.0, 0.0, 0.0));
    Vector<double> e[3] = { a->execTrans(Vector<double>(1.0, 0.0, 0.0)), a->execTrans(Vector<double>(0.0, 1.0, 0.0)),
                            a->execTrans(Vector<double>(0.0, 0.0, 1.0)) };
    for (int k=0; k<3; k++) {
        m[0][k] = e[k].x - o.x;
        m[1][k] = e[k].y - o.y;
        m[2][k] = e[k].z - o.z;
    }
    m[0][3] = o.x; m[1][3] = o.y; m[2][3] = o.z;
}


/// 3x3 部分の最大の絶対値
static double  _fbx_max_abs_matrix3(const double m[4][4])
{
    double mx = 0.0;
    for (int i=0; i<3; i++) for (int j=0; j<3; j++) mx = Max(mx, fabs(m[i][j]));
    return mx;
}


/// 3x3 部分が相似変換（直交行列 x 等方スケール）か．tol は相対誤差（GLTFDataTool の _is_similarity_matrix3() と同じ）
static bool  _fbx_is_similarity_matrix3(const double m[4][4], double tol)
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


/// 3x3 部分を極分解して直交行列部分を r に返す (r の並進は 0)（GLTFDataTool の _polar_rotation_matrix3() と同じ）
static bool  _fbx_polar_rotation_matrix3(const double m[4][4], double r[4][4])
{
    double a[4][4], inv[4][4];
    memset(a, 0, sizeof(a));
    for (int i=0; i<3; i++) for (int j=0; j<3; j++) a[i][j] = m[i][j];
    a[3][3] = 1.0;
    for (int it=0; it<100; it++) {
        if (!_fbx_mtx_inv(a, inv)) return false;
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


/// SL のボーン (mPelvis など．名前が m + 大文字で始まる) か．コリジョンボリューム (PELVIS など) は大文字で始まる
static bool  _fbx_is_sl_bone_name(const std::string& name)
{
    size_t pos = (!name.empty() && name[0]=='"') ? 1 : 0;
    return name.size()>pos+1 && name[pos]=='m' && isupper((unsigned char)name[pos+1]);
}


/// SL のボーンの inverse_bind の線形部分で，最も多くのボーンが共有するものを lmat に返す（GLTFDataTool の _get_common_linear_matrix() と同じ）
static bool  _fbx_get_common_linear_matrix(const std::vector<FBXSkeletonJoint>& joints, double lmat[4][4])
{
    int num = (int)joints.size();
    int best = -1, best_cnt = 0;
    for (int a=0; a<num; a++) {
        if (!_fbx_is_sl_bone_name(joints[a].name)) continue;
        double tol = 1.0e-3*Max(_fbx_max_abs_matrix3(joints[a].inv), JBXL_EPS);
        int cnt = 0;
        for (int b=0; b<num; b++) {
            if (!_fbx_is_sl_bone_name(joints[b].name)) continue;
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


/**
static bool  _fbx_get_shell_joints(SkinJointData* skin, tList* list, std::vector<FBXSkeletonJoint>& joints, std::vector<int>& ids)

SHELL のジョイントを joints_list (先頭はアンカー．selectJointsFromXMLTemplate() の結果) の順番に作る．
GLTFData::checkSkinJoints() と同じ検査（id の範囲と重複，名前と joint_names[id] の一致，要素数と num_joints の一致）に加えて，
名前の完全な一致，SHELL の中での名前の重複，inverse_bind が正則なアフィン変換の行列であることを検査する．
テンプレートに無いジョイントがある場合は要素数が一致しないので false になる（glTF と同じ）．

@param[out] joints  ジョイント（name, parent, inv = inverse_bind, mtx = inverse_bind^-1）
@param[out] ids     各ジョイントの skin での番号（重みの添字）
@retval false  不正なデータ．警告を表示する．
*/
static bool  _fbx_get_shell_joints(SkinJointData* skin, tList* list, std::vector<FBXSkeletonJoint>& joints, std::vector<int>& ids)
{
    joints.clear();
    ids.clear();
    if (skin==NULL || list==NULL) return false;
    int num = skin->num_joints;
    if (num<=0 || skin->inverse_bind==NULL || skin->joint_names.get_size()<num) {
        PRINT_MESG("FBXData::addShell: WARNING: invalid skin joint data (number of joints = %d).\n", num);
        return false;
    }

    std::vector<char> used((size_t)num, 0);
    tList* top = list->next;                // top is anchor
    for (tList* jl=top; jl!=NULL; jl=jl->next) {
        if ((int)joints.size()>=num) {
            PRINT_MESG("FBXData::addShell: WARNING: number of joints list is larger than number of joints (%d).\n", num);
            return false;
        }
        int jnt = jl->ldat.id;
        if (jnt<0 || jnt>=num || used[jnt]) {
            PRINT_MESG("FBXData::addShell: WARNING: joint number (%d) is out of range or duplicated.\n", jnt);
            return false;
        }
        used[jnt] = 1;
        const char* name = skin->joint_names.get_value(jnt);
        const char* lnam = (const char*)jl->ldat.val.buf;
        if (name==NULL || lnam==NULL || std::string("\"") + name + "\""!=lnam) {
            PRINT_MESG("FBXData::addShell: WARNING: joint is not in the correct order. %s != \"%s\"\n",
                                            lnam!=NULL ? lnam : "(null)", name!=NULL ? name : "(null)");
            return false;
        }
        for (size_t k=0; k<joints.size(); k++) {
            if (joints[k].name==lnam) {
                PRINT_MESG("FBXData::addShell: WARNING: joint name %s is duplicated.\n", lnam);
                return false;
            }
        }
        FBXSkeletonJoint joint;
        joint.name = lnam;
        for (tList* jp=top; jp!=NULL; jp=jp->next) {              // テンプレートでの親（GLTFDataTool の _get_joint_parent_num() と同じ）
            if (jp!=jl && jp->ldat.id==jl->ldat.lv) {
                if (jp->ldat.val.buf!=NULL) joint.parent = (const char*)jp->ldat.val.buf;
                break;
            }
        }
        if (!_fbx_get_element_matrix(skin->inverse_bind[jnt], joint.inv) || !_fbx_mtx_inv(joint.inv, joint.mtx)) {
            PRINT_MESG("FBXData::addShell: WARNING: inverse bind matrix of joint %s is invalid or singular.\n", lnam);
            return false;
        }
        joints.push_back(joint);
        ids.push_back(jnt);
    }
    if ((int)joints.size()!=num) {
        PRINT_MESG("FBXData::addShell: WARNING: number of joints list (%d) is different from number of joints (%d).\n", (int)joints.size(), num);
        return false;
    }
    // SHELL の階層が循環しないこと (自己参照は親無しとして扱う．親の id がリストに無い場合も親無し = テンプレートの根)
    for (size_t j=0; j<joints.size(); j++) {
        std::string p = joints[j].parent;
        size_t cnt = 0;
        while (!p.empty() && cnt<=joints.size()) {
            std::string next;
            for (size_t k=0; k<joints.size(); k++) if (joints[k].name==p) { next = joints[k].parent; break;}
            p = next;
            cnt++;
        }
        if (cnt>joints.size()) {
            PRINT_MESG("FBXData::addShell: WARNING: joint hierarchy of the shell has a cycle (%s).\n", joints[j].name.c_str());
            return false;
        }
    }
    return true;
}


/**
static bool  _fbx_template_index(const FBXJointsTemplate& tmpl, std::map<std::string, int>& index)

正規の階層 tmpl の名前からインデックスへの対応を作る．名前の重複，親のインデックスの範囲外，循環がある場合は false．
*/
static bool  _fbx_template_index(const FBXJointsTemplate& tmpl, std::map<std::string, int>& index)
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


/**
static bool  _fbx_merge_hierarchy(const std::vector<FBXSkeletonJoint>& joints, const std::vector<FBXSkeletonView>& views,
                                  const FBXJointsTemplate* tmpl, std::vector<int>& parent)

スケルトンの全ての SHELL の階層 (views) と矛盾しない一つの木 (parent) を作る．

joints_list の親は，テンプレートの木で joints_list にある最も近い祖先である (selectJointsFromXMLTemplate() は，選ばれなかった
ジョイントの子を格上げする: del_tTree_node())．

<ul>
<li>正規の階層 tmpl (間引く前のテンプレートの木) がある場合: ジョイント j の親は，tmpl での j の祖先のうち，スケルトンの
  ジョイントの集合にある最も近いもの (無い場合は根)．tmpl に無いジョイントがある場合は false．</li>
<li>tmpl が無い場合: ジョイント j の親の候補は，j を含む各 SHELL での j の親．候補のうち，他の全ての候補を祖先に持つもの
  (最も深いもの) を親にする．祖先の関係は，全ての SHELL の親子の関係を合わせて推移的に辿る (異なる SHELL にまたがる関係も使う)．
  例: SHELL が A→B, B→C, C→D, A→D の場合，D の候補 C, A のうち C が (C→B→A で) A を祖先に持つので，D の親は C．
  そのような候補が無い場合 (祖先の関係が分からない異なる親) は false．関係が分からないものは推測しない．</li>
<li>どちらの場合も，作った木が循環する場合，作った木を各 SHELL のジョイントの集合に制限したときの最も近い祖先が，その SHELL
  での親と一致しない場合は，矛盾として false を返す．
  例: 同じ A, B, C を持つ SHELL 1 が A→B, A→C，SHELL 2 が A→B→C の場合は矛盾．</li>
<li>view の要素数の不一致，範囲外のインデックス，自己参照，重複，親が同じ SHELL に無い場合も false．</li>
</ul>

@retval true   parent に統合した親のインデックス (-1 は根) を返す．
@retval false  矛盾がある．
*/
static bool  _fbx_merge_hierarchy(const std::vector<FBXSkeletonJoint>& joints, const std::vector<FBXSkeletonView>& views,
                                  const FBXJointsTemplate* tmpl, std::vector<int>& parent)
{
    int njnt = (int)joints.size();
    parent.assign(njnt, -1);

    // 各 SHELL での親 (vparent[v][j]．SHELL に無い場合は -2)
    std::vector<std::vector<int> > vparent(views.size(), std::vector<int>(njnt, -2));
    for (size_t v=0; v<views.size(); v++) {
        if (views[v].joints.size()!=views[v].parent.size()) return false;
        for (size_t k=0; k<views[v].joints.size(); k++) {
            int j = views[v].joints[k], p = views[v].parent[k];
            if (j<0 || j>=njnt || p<-1 || p>=njnt || p==j || vparent[v][j]!=-2) return false;
            vparent[v][j] = p;
        }
        for (size_t k=0; k<views[v].joints.size(); k++) {          // 親も同じ SHELL のジョイントであること
            int p = views[v].parent[k];
            if (p>=0 && vparent[v][p]==-2) return false;
        }
    }

    if (tmpl!=NULL) {
        // 正規の階層での最も近い祖先
        std::map<std::string, int> index;
        if (!_fbx_template_index(*tmpl, index)) return false;
        int ntmp = (int)tmpl->names.size();
        std::vector<int> t2s(ntmp, -1);             // tmpl のインデックス → スケルトンのインデックス
        std::vector<int> s2t(njnt, -1);
        for (int j=0; j<njnt; j++) {
            std::map<std::string, int>::const_iterator it = index.find(joints[j].name);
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
        // 全ての SHELL の親子の関係 (子 → 親の辺)
        std::vector<std::vector<int> > up(njnt);
        for (size_t v=0; v<views.size(); v++) {
            for (int j=0; j<njnt; j++) {
                int p = vparent[v][j];
                if (p>=0 && std::find(up[j].begin(), up[j].end(), p)==up[j].end()) up[j].push_back(p);
            }
        }
        // a が b の祖先か (b から子 → 親の辺を推移的に辿って a に着くか)
        struct Anc {
            static bool  is(const std::vector<std::vector<int> >& up, int a, int b) {
                std::vector<char> seen(up.size(), 0);
                std::vector<int>  stack(1, b);
                seen[b] = 1;
                while (!stack.empty()) {
                    int c = stack.back();
                    stack.pop_back();
                    for (size_t k=0; k<up[c].size(); k++) {
                        int p = up[c][k];
                        if (p==a) return true;
                        if (!seen[p]) { seen[p] = 1; stack.push_back(p);}
                    }
                }
                return false;
            }
        };
        for (int j=0; j<njnt; j++) {
            const std::vector<int>& cand = up[j];
            if (cand.empty()) continue;
            int best = -1;
            for (size_t c=0; c<cand.size() && best<0; c++) {
                bool deepest = true;
                for (size_t d=0; d<cand.size() && deepest; d++) {
                    if (d!=c && !Anc::is(up, cand[d], cand[c])) deepest = false;
                }
                if (deepest) best = cand[c];
            }
            if (best<0) return false;
            parent[j] = best;
        }
    }

    // 循環の検査
    for (int j=0; j<njnt; j++) {
        int p = parent[j], cnt = 0;
        while (p>=0 && cnt<=njnt) { p = parent[p]; cnt++;}
        if (cnt>njnt) return false;
    }
    // 各 SHELL のジョイントの集合に制限したときの最も近い祖先が，その SHELL での親と一致すること
    for (size_t v=0; v<views.size(); v++) {
        for (size_t k=0; k<views[v].joints.size(); k++) {
            int j = views[v].joints[k];
            int p = parent[j];
            while (p>=0 && vparent[v][p]==-2) p = parent[p];
            if (p!=views[v].parent[k]) return false;
        }
    }
    return true;
}


/// SHELL の joints_list での親の，SHELL 内のインデックス (無い場合は -1)
static std::vector<int>  _fbx_shell_parents(const std::vector<FBXSkeletonJoint>& shell_joints)
{
    int nshell = (int)shell_joints.size();
    std::vector<int> sparent(nshell, -1);
    for (int j=0; j<nshell; j++) {
        if (shell_joints[j].parent.empty()) continue;
        for (int k=0; k<nshell; k++) {
            if (k!=j && shell_joints[k].name==shell_joints[j].parent) { sparent[j] = k; break;}
        }
    }
    return sparent;
}


/**
static bool  _fbx_register_skin(std::vector<FBXSkeleton>& skeletons, const std::vector<FBXSkeletonJoint>& shell_joints,
                                const double bind_shape[4][4], const double trans[4][4], FBXShellData& shell,
                                const std::vector<FBXJointsTemplate>& tmpls, int tmpl_no)

SHELL のジョイントをスケルトンに登録し，shell.skeleton, shell.joints, shell.skin を設定する（行列は GLTFData::registerSkinJoints() と同じ方法）．

<ul>
<li>最初に bind_shape と trans が有限のアフィン変換で，bind_shape が正則であることを検査する（新しいスケルトンと共有の両方）．</li>
<li>ジョイント j のバインド時の行列（SHELL のバインド空間）を B(j) = inverse_bind[j]^-1 とする．</li>
<li>共通するすべてのジョイントで G(j) = X * B(j) となる定数行列 X (= G(r) * inverse_bind(r)) が存在し，正規の階層 (tmpl_no．
  tmpls のインデックス．不明な場合は -1) が同じで，かつ階層が矛盾しない (_fbx_merge_hierarchy()) スケルトンがあれば，それを使う（誤差は FBX_JOINT_EPS．スケルトンに無いジョイントは X * B(j) として追加する）．
  行列は一致するが階層が矛盾する場合は，警告を表示して次の候補を調べる．</li>
<li>無ければ新しいスケルトンを作る．Armature = trans * bind_shape^-1 (trans は SHELL の変換．ワールド座標)，X = I．
  SL のボーンが共有する inverse_bind の線形部分 L に対して Armature * L^-1 が相似変換でない（rez された形状が歪んでいる）場合は，
  Armature の線形部分を「極分解の回転 * L」に置き換え，bind_shape の並進（メッシュの中心）の位置を保つ．</li>
<li>SHELL の頂点の変換は skin = Armature * X * bind_shape．X，追加するジョイントの行列，skin が有限で正則であることを検査する．
  バインドポーズのジョイント j の行列 Armature * G(j) と逆バインド行列 inverse_bind(j) * bind_shape から，
  Armature * G(j) * inverse_bind(j) * bind_shape = skin となり，スキンの変形の前後で頂点が一致する．</li>
</ul>

skeletons は全ての検査が成功した場合だけ変更する（作業用の複製で検査し，最後に確定する．例外 (std::bad_alloc) の場合も変更しない）．

@retval false  行列が不正 (有限でない，特異) か，階層を作れない．警告を表示する．skeletons と shell は変更しない．
*/
static bool  _fbx_register_skin(std::vector<FBXSkeleton>& skeletons, const std::vector<FBXSkeletonJoint>& shell_joints,
                                const double bind_shape[4][4], const double trans[4][4], FBXShellData& shell,
                                const std::vector<FBXJointsTemplate>& tmpls, int tmpl_no)
{
    int nshell = (int)shell_joints.size();
    if (nshell<=0) return false;
    if (tmpl_no>=(int)tmpls.size()) return false;
    const FBXJointsTemplate* tmpl = (tmpl_no>=0) ? &tmpls[tmpl_no] : NULL;

    // 共有と新規の両方で必要な検査
    double inv_bind_shape[4][4];
    if (!_fbx_mtx_affine(bind_shape) || !_fbx_mtx_inv(bind_shape, inv_bind_shape)) {
        PRINT_MESG("FBXData::addShell: WARNING: bind shape matrix is not finite or singular.\n");
        return false;
    }
    if (!_fbx_mtx_affine(trans)) {
        PRINT_MESG("FBXData::addShell: WARNING: transform of the shell is not finite.\n");
        return false;
    }

    // SHELL での親 (SHELL 内のインデックス)
    std::vector<int> sparent = _fbx_shell_parents(shell_joints);

    FBXSkeleton work;               // 確定する候補のスケルトン（作業用の複製）
    std::vector<int> jidx;          // SHELL のジョイントの work 内のインデックス
    double xmtx[4][4];
    int  skl = -1;
    bool hierarchy_conflict = false;

    // 共通するジョイントで G(j) = X * B(j) となり，階層が矛盾しないスケルトンを探す
    for (int s=0; s<(int)skeletons.size() && skl<0; s++) {
        const FBXSkeleton& skeleton = skeletons[s];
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
        double x[4][4];
        _fbx_mtx_mul(skeleton.joints[shared[ref]].mtx, shell_joints[ref].inv, x);     // X = G(r) * inverse_bind(r)
        double xinv[4][4];
        if (!_fbx_mtx_affine(x) || !_fbx_mtx_inv(x, xinv)) continue;

        // G(j)^-1 * X * B(j) が単位行列か（並進はジョイント空間での誤差）
        bool match = true;
        for (int j=0; j<nshell && match; j++) {
            if (shared[j]<0) continue;
            double e[4][4];
            _fbx_mtx_mul(x, shell_joints[j].mtx, e);
            _fbx_mtx_mul(skeleton.joints[shared[j]].inv, e, e);
            for (int i=0; i<3 && match; i++) {
                for (int m=0; m<4; m++) {
                    if (!(fabs(e[i][m] - ((i==m) ? 1.0 : 0.0))<=FBX_JOINT_EPS)) { match = false; break;}
                }
            }
        }
        if (!match) continue;

        bool identity = true;
        for (int i=0; i<4; i++) for (int m=0; m<4; m++) if (x[i][m]!=((i==m) ? 1.0 : 0.0)) identity = false;

        // 作業用の複製にジョイントと階層を追加して，階層を統合できるか調べる
        FBXSkeleton cand = skeleton;
        std::vector<int> cidx(nshell, -1);
        bool ok = true;
        for (int j=0; j<nshell && ok; j++) {
            if (shared[j]>=0) { cidx[j] = shared[j]; continue;}
            FBXSkeletonJoint joint = shell_joints[j];
            if (!identity) {
                _fbx_mtx_mul(x, shell_joints[j].mtx, joint.mtx);        // G(j) = X * B(j)
                if (!_fbx_mtx_affine(joint.mtx) || !_fbx_mtx_inv(joint.mtx, joint.inv)) ok = false;
            }
            cand.joints.push_back(joint);
            cidx[j] = (int)cand.joints.size() - 1;
        }
        if (!ok) continue;
        FBXSkeletonView view;
        for (int j=0; j<nshell; j++) {
            view.joints.push_back(cidx[j]);
            view.parent.push_back(sparent[j]>=0 ? cidx[sparent[j]] : -1);
        }
        cand.views.push_back(view);
        std::vector<int> merged;
        if (!_fbx_merge_hierarchy(cand.joints, cand.views, tmpl, merged)) {
            hierarchy_conflict = true;
            continue;
        }
        for (size_t k=0; k<cand.joints.size(); k++) cand.joints[k].parent = (merged[k]>=0) ? cand.joints[merged[k]].name : std::string();
        skl = s;
        work.joints.swap(cand.joints);
        work.views.swap(cand.views);
        memcpy(work.armature, cand.armature, sizeof(work.armature));
        jidx.swap(cidx);
        memcpy(xmtx, x, sizeof(x));
    }
    if (hierarchy_conflict && skl<0) {
        PRINT_MESG("FBXData::addShell: joint hierarchy of the shell conflicts with other shells. another skeleton is used.\n");
    }

    bool new_skeleton = (skl<0);
    if (new_skeleton) {
        work.tmpl = tmpl_no;
        _fbx_mtx_identity(xmtx);
        _fbx_mtx_mul(trans, inv_bind_shape, work.armature);

        // rez された形状が bind_shape と違う比率に歪んでいる場合の補正（GLTFData::registerSkinJoints() と同じ）
        double lmat[4][4];
        if (_fbx_get_common_linear_matrix(shell_joints, lmat)) {
            double linv[4][4], q[4][4];
            if (_fbx_mtx_inv(lmat, linv)) {
                _fbx_mtx_mul(work.armature, linv, q);
                double rot[4][4];
                if (!_fbx_is_similarity_matrix3(q, FBX_SIMILAR_EPS) && _fbx_polar_rotation_matrix3(q, rot)) {
                    double center[3], before[3], after[3];
                    for (int i=0; i<3; i++) center[i] = bind_shape[i][3];
                    for (int i=0; i<3; i++) before[i] = work.armature[i][0]*center[0] + work.armature[i][1]*center[1] + work.armature[i][2]*center[2] + work.armature[i][3];
                    double arm[4][4];
                    _fbx_mtx_mul(rot, lmat, arm);
                    for (int i=0; i<3; i++) {
                        after[i] = arm[i][0]*center[0] + arm[i][1]*center[1] + arm[i][2]*center[2];
                        arm[i][3] = before[i] - after[i];
                    }
                    arm[3][0] = arm[3][1] = arm[3][2] = 0.0;
                    arm[3][3] = 1.0;
                    memcpy(work.armature, arm, sizeof(arm));
                    PRINT_MESG("FBXData::addShell: shape of the rezzed shell is distorted from the bind shape. the skeleton is placed in avatar scale.\n");
                }
            }
        }
        double inv_arm[4][4];
        if (!_fbx_mtx_affine(work.armature) || !_fbx_mtx_inv(work.armature, inv_arm)) {
            PRINT_MESG("FBXData::addShell: WARNING: armature matrix is not finite or singular.\n");
            return false;
        }
        for (int j=0; j<nshell; j++) {
            work.joints.push_back(shell_joints[j]);
            jidx.push_back(j);
        }
        FBXSkeletonView view;
        view.joints = jidx;
        view.parent = sparent;
        work.views.push_back(view);
        std::vector<int> merged;
        if (!_fbx_merge_hierarchy(work.joints, work.views, tmpl, merged)) {
            PRINT_MESG("FBXData::addShell: WARNING: joint hierarchy of the shell is invalid.\n");
            return false;
        }
        for (size_t k=0; k<work.joints.size(); k++) work.joints[k].parent = (merged[k]>=0) ? work.joints[merged[k]].name : std::string();
        if (!skeletons.empty()) {
            PRINT_MESG("FBXData::addShell: joints of the shell do not match other shells. another skeleton is used.\n");
        }
    }

    // 頂点の変換 skin = Armature * X * bind_shape．ジョイントの大域変換 Armature * G(j) も有限で正則であること
    double skin[4][4], sinv[4][4];
    _fbx_mtx_mul(xmtx, bind_shape, skin);
    _fbx_mtx_mul(work.armature, skin, skin);
    if (!_fbx_mtx_affine(skin) || !_fbx_mtx_inv(skin, sinv)) {
        PRINT_MESG("FBXData::addShell: WARNING: skin matrix is not finite or singular.\n");
        return false;
    }
    for (int j=0; j<nshell; j++) {
        double g[4][4], ginv[4][4];
        _fbx_mtx_mul(work.armature, work.joints[jidx[j]].mtx, g);
        if (!_fbx_mtx_affine(g) || !_fbx_mtx_inv(g, ginv)) {
            PRINT_MESG("FBXData::addShell: WARNING: matrix of joint %s is not finite or singular.\n", shell_joints[j].name.c_str());
            return false;
        }
    }

    // 確定（push_back() と swap() の後は例外を投げない処理だけ）
    if (new_skeleton) {
        skeletons.push_back(work);
        skl = (int)skeletons.size() - 1;
    }
    else {
        skeletons[skl].joints.swap(work.joints);
        skeletons[skl].views.swap(work.views);
    }
    shell.skeleton = skl;
    shell.joints.swap(jidx);
    memcpy(shell.skin, skin, sizeof(skin));
    return true;
}


/// スケルトン a と b の内容を交換する（例外を投げない）
static void  _fbx_swap_skeleton(FBXSkeleton& a, FBXSkeleton& b)
{
    a.joints.swap(b.joints);
    a.views.swap(b.views);
    double t[4][4];
    memcpy(t, a.armature, sizeof(t));
    memcpy(a.armature, b.armature, sizeof(t));
    memcpy(b.armature, t, sizeof(t));
    int n = a.tmpl; a.tmpl = b.tmpl; b.tmpl = n;
}


/**
static bool  _fbx_merge_skeletons(std::vector<FBXSkeleton>& skeletons, std::vector<FBXShellData>& shells,
                                  const std::vector<FBXJointsTemplate>& tmpls, int a, int b)

スケルトン b (a < b) を a に統合できる場合は統合する（後から登録した SHELL が，別々に作られたスケルトンの橋渡しになる場合）．

統合の条件は SHELL の共有の条件 (_fbx_register_skin()) と同じ:
<ul>
<li>正規の階層 (tmpl) が同じで，共通するジョイントがあり，共通する全てのジョイントで Ga(j) = Y * Gb(j) となる定数行列
  Y (= Ga(r) * Gb(r)^-1) が存在する（誤差は FBX_JOINT_EPS）．名前が同じだけでは統合しない．</li>
<li>両方の SHELL の階層 (views) を _fbx_merge_hierarchy() で統合できる．</li>
<li>Y，追加するジョイントの行列 Y * Gb(j)，Armature_a * G(j)，b の SHELL の新しい skin が有限で正則である．
b を使っていた SHELL は，a の Armature に対して置かれる (b の SHELL を後から共有で登録した場合と同じ)．
skin' = Armature_a * Y * Armature_b^-1 * skin．shell.joints は a のインデックスにする．b を削除し，b より後のスケルトンの
インデックスを 1 減らす．</li>
</ul>

全ての検査と確保を作業用のデータで行い，最後に例外を投げない処理だけで確定する．std::bad_alloc を投げる場合がある (何も変更しない)．

@retval true  統合した．
*/
static bool  _fbx_merge_skeletons(std::vector<FBXSkeleton>& skeletons, std::vector<FBXShellData>& shells,
                                  const std::vector<FBXJointsTemplate>& tmpls, int a, int b)
{
    if (a<0 || b<=a || b>=(int)skeletons.size()) return false;
    const FBXSkeleton& sa = skeletons[a];
    const FBXSkeleton& sb = skeletons[b];
    if (sa.tmpl!=sb.tmpl || sa.tmpl>=(int)tmpls.size()) return false;
    const FBXJointsTemplate* tmpl = (sa.tmpl>=0) ? &tmpls[sa.tmpl] : NULL;

    int nb = (int)sb.joints.size();
    std::vector<int> bmap(nb, -1);
    int ref = -1;
    for (int k=0; k<nb; k++) {
        for (int m=0; m<(int)sa.joints.size(); m++) {
            if (sa.joints[m].name==sb.joints[k].name) { bmap[k] = m; break;}
        }
        if (ref<0 && bmap[k]>=0) ref = k;
    }
    if (ref<0) return false;                    // 共通するジョイントが無い
    FBX_TEST_POINT(14);

    double y[4][4], yinv[4][4];
    _fbx_mtx_mul(sa.joints[bmap[ref]].mtx, sb.joints[ref].inv, y);     // Y = Ga(r) * Gb(r)^-1
    if (!_fbx_mtx_affine(y) || !_fbx_mtx_inv(y, yinv)) return false;
    for (int k=0; k<nb; k++) {
        if (bmap[k]<0) continue;
        double e[4][4];
        _fbx_mtx_mul(y, sb.joints[k].mtx, e);
        _fbx_mtx_mul(sa.joints[bmap[k]].inv, e, e);
        for (int i=0; i<3; i++) {
            for (int m=0; m<4; m++) {
                if (!(fabs(e[i][m] - ((i==m) ? 1.0 : 0.0))<=FBX_JOINT_EPS)) return false;
            }
        }
    }
    bool identity = true;
    for (int i=0; i<4; i++) for (int m=0; m<4; m++) if (y[i][m]!=((i==m) ? 1.0 : 0.0)) identity = false;

    // 作業用の複製
    FBXSkeleton cand = sa;
    size_t first_new = cand.joints.size();
    for (int k=0; k<nb; k++) {
        if (bmap[k]>=0) continue;
        FBXSkeletonJoint joint = sb.joints[k];
        if (!identity) {
            _fbx_mtx_mul(y, sb.joints[k].mtx, joint.mtx);       // G(j) = Y * Gb(j)
            if (!_fbx_mtx_affine(joint.mtx) || !_fbx_mtx_inv(joint.mtx, joint.inv)) return false;
        }
        cand.joints.push_back(joint);
        bmap[k] = (int)cand.joints.size() - 1;
    }
    for (size_t v=0; v<sb.views.size(); v++) {
        FBXSkeletonView view;
        for (size_t k=0; k<sb.views[v].joints.size(); k++) {
            int j = sb.views[v].joints[k], p = sb.views[v].parent[k];
            if (j<0 || j>=nb || p<-1 || p>=nb) return false;
            view.joints.push_back(bmap[j]);
            view.parent.push_back(p>=0 ? bmap[p] : -1);
        }
        cand.views.push_back(view);
    }
    std::vector<int> merged;
    if (!_fbx_merge_hierarchy(cand.joints, cand.views, tmpl, merged)) return false;
    for (size_t k=0; k<cand.joints.size(); k++) cand.joints[k].parent = (merged[k]>=0) ? cand.joints[merged[k]].name : std::string();
    for (size_t k=first_new; k<cand.joints.size(); k++) {
        double g[4][4], ginv[4][4];
        _fbx_mtx_mul(cand.armature, cand.joints[k].mtx, g);
        if (!_fbx_mtx_affine(g) || !_fbx_mtx_inv(g, ginv)) return false;
    }

    // b を使う SHELL の新しい skin とジョイントのインデックス
    double binv[4][4], m[4][4];
    if (!_fbx_mtx_inv(sb.armature, binv)) return false;
    _fbx_mtx_mul(y, binv, m);
    _fbx_mtx_mul(cand.armature, m, m);                           // Armature_a * Y * Armature_b^-1
    if (!_fbx_mtx_affine(m)) return false;
    struct Skin { double m[4][4];};
    std::vector<size_t> sidx;
    std::vector<Skin>   skins;
    std::vector<std::vector<int> > sjoints;
    for (size_t s=0; s<shells.size(); s++) {
        if (shells[s].skeleton!=b) continue;
        Skin sk;
        double sinv[4][4];
        _fbx_mtx_mul(m, shells[s].skin, sk.m);
        if (!_fbx_mtx_affine(sk.m) || !_fbx_mtx_inv(sk.m, sinv)) return false;
        std::vector<int> jn(shells[s].joints.size());
        for (size_t c=0; c<jn.size(); c++) {
            int j = shells[s].joints[c];
            if (j<0 || j>=nb) return false;
            jn[c] = bmap[j];
        }
        sidx.push_back(s);
        skins.push_back(sk);
        sjoints.push_back(jn);
    }

    // 確定（例外を投げない処理だけ）
    skeletons[a].joints.swap(cand.joints);
    skeletons[a].views.swap(cand.views);
    for (size_t i=0; i<sidx.size(); i++) {
        FBXShellData& shell = shells[sidx[i]];
        shell.skeleton = a;
        shell.joints.swap(sjoints[i]);
        memcpy(shell.skin, skins[i].m, sizeof(shell.skin));
    }
    for (size_t s=0; s<shells.size(); s++) {
        if (shells[s].skeleton>b) shells[s].skeleton--;
    }
    for (int k=b; k+1<(int)skeletons.size(); k++) _fbx_swap_skeleton(skeletons[k], skeletons[k+1]);
    skeletons.pop_back();
    return true;
}


/// 統合できるスケルトンが無くなるまで _fbx_merge_skeletons() を繰り返す．統合した数を返す
static int  _fbx_bridge_skeletons(std::vector<FBXSkeleton>& skeletons, std::vector<FBXShellData>& shells, const std::vector<FBXJointsTemplate>& tmpls)
{
    int count = 0;
    bool again = true;
    while (again) {
        again = false;
        for (int a=0; a<(int)skeletons.size() && !again; a++) {
            for (int b=a+1; b<(int)skeletons.size() && !again; b++) {
                if (_fbx_merge_skeletons(skeletons, shells, tmpls, a, b)) { count++; again = true;}
            }
        }
    }
    return count;
}


/// FACET の形状の検査．0: 正常，1: 頂点と UV の数が違う，2: 有効な形状が無い，3: 不正なインデックス，4: 有限でない頂点
static int  _fbx_check_facet(MeshFacetNode* facet)
{
    if (facet->num_vertex != facet->num_texcrd) return 1;
    if (facet->num_vertex<=0 || facet->num_index<3 || facet->num_index%3!=0 ||
        facet->data_index==NULL || facet->vertex_value==NULL || facet->texcrd_value==NULL) return 2;
    for (int i=0; i<facet->num_index; i++) {
        if (facet->data_index[i]<0 || facet->data_index[i]>=facet->num_vertex) return 3;
    }
    for (int i=0; i<facet->num_vertex; i++) {
        if (!std::isfinite(facet->vertex_value[i].x) || !std::isfinite(facet->vertex_value[i].y) || !std::isfinite(facet->vertex_value[i].z)) {
            return 4;
        }
    }
    return 0;
}


/**
 FBX 用の重みの作業領域．出力する（_fbx_check_facet() が 0 の）FACET だけを一時的な FACET のリストに繋ぐ．
 一時的な FACET の weight_value は，有効な重みだけを (c, w) の組の並びで持つ新しい配列で，元の FACET の weight_value は変更しない．
 c は SHELL のジョイントの順番 (joint_ids[c] が元の weight_value の添字)，w は正の重み．組は c の昇順．有効な重みの無い頂点は
 要素数 0 の配列．0 以下の値，SHELL のジョイントに無い添字の値，配列の外の添字は持たない．
 有効な重みの無い頂点は，この配列に対して jbxl::FillEmptyWeights()（DAE と glTF と共通の処理．最も近い頂点の重みをコピー）
 で補う．FillEmptyWeights() は配列の全要素の合計が正の頂点を「重みを持つ」と判定し，補完では配列をそのまま複製するので，
 (c, w) の組の並び (c >= 0, w > 0) でも判定と複製の意味は変わらない (有効な重みを持つ頂点だけが補完元になる)．
 作業領域は有効な影響の数に比例し，SHELL のジョイント数 x 頂点数の密な配列は確保しない．
 頂点の領域は元の FACET のものを参照する（解放しない）．呼び出し側の MeshObjectData の FACET のリストの構造は変更しない．
*/
class  FBXWeightFacets
{
public:
    std::vector<MeshFacetNode*> tmp;        ///< 一時的な FACET
    std::vector<MeshFacetNode*> org;        ///< 対応する元の FACET

    ~FBXWeightFacets(void) {
        for (size_t i=0; i<tmp.size(); i++) {
            if (tmp[i]==NULL) continue;
            tmp[i]->vertex_value = NULL;                // 元の FACET の領域
            tmp[i]->next = tmp[i]->prev = NULL;
            delete tmp[i];                              // weight_value (作業用の配列) は MeshFacetNode のデストラクタで解放
        }
    }

    /// facet に対応する一時的な FACET．無い場合は NULL
    MeshFacetNode* find(MeshFacetNode* facet) {
        for (size_t i=0; i<org.size(); i++) if (org[i]==facet) return tmp[i];
        return NULL;
    }

    /// 元の FACET の頂点 i の有効な重みの数
    static int  count(MeshFacetNode* fp, int i, const std::vector<int>& joint_ids) {
        if (fp->weight_value==NULL) return 0;
        int jnum = fp->weight_value[i].get_size();
        int k = 0;
        for (size_t c=0; c<joint_ids.size(); c++) {
            int id = joint_ids[c];
            if (id>=0 && id<jnum && fp->weight_value[i].get_value(id)>0) k++;
        }
        return k;
    }

    /**
     @param  facet      SHELL の FACET のリスト
     @param  joint_ids  SHELL のジョイント c の，weight_value の中での添字 (0 以上．_fbx_get_shell_joints() で検査済み)
     @param  valid      有効な重みを入力に持っていた頂点の数（補完の前）
     @param  filled     補完した頂点の数
     @retval 0 正常（出力する全ての頂点が有効な重みを持つ），1 有効な重みを持つ頂点が無い，-1 メモリ不足．
     確保の前に全ての FACET を走査して，有効な重みを持つ頂点が無い場合は何も確保せずに 1 を返す．
     出力する重みの数の下限 (有効な影響の数 + 補完する頂点の数) が FBX の上限 (_fbx_limit．Cluster の Indexes 4 バイトと
     Weights 8 バイト) を超える場合は std::length_error (FBXDATA_ERR_SIZE) を投げる．
     補完する頂点がある場合は，補完元を FindEmptyWeightSources() で決めてから，補完後の実際の重みの総数 (有効な影響の数 +
     各補完先の補完元の影響の数) を積算し，上限を超える場合は重みを複製する前に std::length_error を投げる．複製で確保する
     作業領域がアドレス空間 (size_t) を超える場合は std::bad_alloc を投げる．元の FACET の重みは変更しない．
     std::bad_alloc を投げる場合がある
    */
    int  fill(MeshFacetNode* facet, const std::vector<int>& joint_ids, long long& valid, long long& filled) {
        valid = filled = 0;
        unsigned long long work = 0;                    // 確保した作業領域の大きさ (バイト)
#ifdef FBXDATA_TEST_HOOKS
        _fbx_test_wwork_bytes = 0;
        _fbx_test_fill_total  = 0;
#endif
        int nj = (int)joint_ids.size();
        if (nj<=0) return 1;

        // 確保の前の走査
        size_t cnt = 0;
        unsigned long long ninfl = 0, nempty = 0;
        int maxk = 0;
        for (MeshFacetNode* fp=facet; fp!=NULL; fp=fp->next) {
            if (_fbx_check_facet(fp)!=0) continue;
            cnt++;
            for (int i=0; i<fp->num_vertex; i++) {
                int k = count(fp, i, joint_ids);
                if (k>0) { valid++; ninfl += (unsigned long long)k; if (k>maxk) maxk = k;}
                else nempty++;
            }
        }
        if (cnt==0 || valid==0) return 1;
        if (maxk>0x3fffffff) throw std::length_error("FBXData::addShell: too many weights");
        // 出力する重みの数の下限 (頂点数 x ジョイント数は int x int なので unsigned long long で桁あふれしない)
        unsigned long long min_out = ninfl + nempty;
        if (min_out<ninfl || min_out>_fbx_limit/12ULL) throw std::length_error("FBXData::addShell: too many weights");

        tmp.reserve(cnt);
        org.reserve(cnt);
        for (MeshFacetNode* fp=facet; fp!=NULL; fp=fp->next) {
            if (_fbx_check_facet(fp)!=0) continue;
            MeshFacetNode* t = new MeshFacetNode();
            t->num_vertex   = fp->num_vertex;
            t->vertex_value = fp->vertex_value;
            if (!tmp.empty()) { tmp.back()->next = t; t->prev = tmp.back();}
            tmp.push_back(t);                   // reserve() したので例外を投げない
            org.push_back(fp);

            FBX_TEST_POINT(13);
            t->weight_value = newArray<ArrayParam<int> >(fp->num_vertex);
            if (t->weight_value==NULL) return -1;
            work += (unsigned long long)sizeof(MeshFacetNode) + (unsigned long long)fp->num_vertex*sizeof(ArrayParam<int>);
#ifdef FBXDATA_TEST_HOOKS
            _fbx_test_wwork_bytes += (unsigned long long)sizeof(MeshFacetNode) + (unsigned long long)fp->num_vertex*sizeof(ArrayParam<int>);
#endif
            for (int i=0; i<fp->num_vertex; i++) {
                int k = count(fp, i, joint_ids);
                if (k<=0) continue;                             // 要素数 0
                ArrayParam<int>& dst = t->weight_value[i];
                dst.init(k*2);
                if (dst.get_size()!=k*2) return -1;
                work += (unsigned long long)k*2*sizeof(int);
#ifdef FBXDATA_TEST_HOOKS
                _fbx_test_wwork_bytes += (unsigned long long)k*2*sizeof(int);
#endif
                int n = 0;
                int jnum = fp->weight_value[i].get_size();
                for (int c=0; c<nj && n<k; c++) {
                    int id = joint_ids[c];
                    if (id<0 || id>=jnum) continue;
                    int w = fp->weight_value[i].get_value(id);
                    if (w>0) { dst.set_value(n*2, c); dst.set_value(n*2+1, w); n++;}
                }
            }
        }

        if (nempty>0) {
            // 補完元の選択 (DAE と glTF と共通の処理) と複製を分け，補完後の重みの総数と作業領域を複製の前に検査する．
            // 補完先は補完元と同じ数の影響を複製するので，総数は「有効な影響の数 + 各補完先の補完元の影響の数」になる
            std::vector<EmptyWeightSource> sources;
            int ret = FindEmptyWeightSources(tmp[0], sources);
            if (ret!=0) return (ret<0) ? -1 : 1;
            unsigned long long total = ninfl;           // 出力する重みの数 (Indexes と Weights の要素数)
            unsigned long long add_bytes = 0;           // 複製で確保する重みの配列の大きさ (バイト)
            for (size_t e=0; e<sources.size(); e++) {
                int n = sources[e].src_facet->weight_value[sources[e].src_index].get_size();   // (c, w) の組なので 2*影響数
                if (n<=0 || n%2!=0) return -1;          // 補完元は有効な重みを持つ (起きない)
                total     += (unsigned long long)(n/2); // 1 回の加算は 2^30 未満で，total が上限を超えた時点で止めるので桁あふれしない
                add_bytes += (unsigned long long)n*sizeof(int);
                if (total>_fbx_limit/12ULL) {
#ifdef FBXDATA_TEST_HOOKS
                    _fbx_test_fill_total = total;
#endif
                    throw std::length_error("FBXData::addShell: too many weights");
                }
            }
            // 作業領域の合計がアドレス空間 (32bit の size_t) を超える場合は確保できない
            if (add_bytes>(unsigned long long)SIZE_MAX - work) throw std::bad_alloc();
#ifdef FBXDATA_TEST_HOOKS
            _fbx_test_fill_total = total;
#endif
            FBX_TEST_POINT(15);
            if (CopyEmptyWeights(sources)!=0) return -1;
            filled = (long long)nempty;
        }
#ifdef FBXDATA_TEST_HOOKS
        // 補完した頂点の複製を含めて数え直す
        unsigned long long bytes = (unsigned long long)tmp.size()*sizeof(MeshFacetNode);
        for (size_t f=0; f<tmp.size(); f++) {
            bytes += (unsigned long long)tmp[f]->num_vertex*sizeof(ArrayParam<int>);
            for (int i=0; i<tmp[f]->num_vertex; i++) bytes += (unsigned long long)tmp[f]->weight_value[i].get_size()*sizeof(int);
        }
        _fbx_test_wwork_bytes = bytes;
#endif
        return 0;
    }
};


/// joints_list の解放（addShell() の終了時）．this->joints_list 自体は解放しない
class  FBXListGuard
{
public:
    tList*  list;
    tList*  keep;
    FBXListGuard(tList* l, tList* k) : list(l), keep(k) {}
    ~FBXListGuard(void) { if (list!=NULL && list!=keep) del_tList(&list);}
};

}   // namespace


/**
bool  FBXData::setJointsHierarchy(tList* hierarchy)

以後の addShell() で使う正規のジョイントの階層（間引く前のジョイントのテンプレートの木）を設定する．
hierarchy は joints_list と同じ形式のリスト（先頭はアンカー．ldat.id はジョイントの ID，ldat.lv は親の ID (根は -1 等の
リストに無い値)，ldat.val はジョイントの名前 ("\"mPelvis\"" のように " が付く)）．内容は複製する（所有権は移らない）．
同じ内容の階層が既にある場合はそれを使う．NULL の場合は，以後の SHELL の正規の階層を不明にする．

階層が分かると，SHELL の joints_list で途中のジョイントが省略されていても，正しい親でスケルトンを統合できる
(_fbx_merge_hierarchy())．正規の階層が違う (又は不明と既知の) SHELL は，同じスケルトンを共有しない．

@param  hierarchy  ジョイントの階層のリスト
@retval false  ID や名前の重複，親子の循環がある．警告を表示して，以後の SHELL の正規の階層を不明にする．
              std::bad_alloc の場合は data_error にする．
*/
bool  FBXData::setJointsHierarchy(tList* hierarchy)
{
    this->joints_template_no = -1;
    if (hierarchy==NULL) return true;

    try {
        FBXJointsTemplate tmpl;
        std::map<int, int> ids;         // ID → インデックス
        std::vector<int>   pid;
        for (tList* lp=hierarchy->next; lp!=NULL; lp=lp->next) {
            if (lp->ldat.val.buf==NULL || !ids.insert(std::make_pair(lp->ldat.id, (int)tmpl.names.size())).second) {
                PRINT_MESG("FBXData::setJointsHierarchy: WARNING: joints hierarchy is invalid (duplicated id). it is not used.\n");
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
        if (tmpl.names.empty() || !_fbx_template_index(tmpl, index)) {
            PRINT_MESG("FBXData::setJointsHierarchy: WARNING: joints hierarchy is invalid (empty, duplicated name or cycle). it is not used.\n");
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
        if (this->output_error==FBXDATA_ERR_NONE) this->output_error = FBXDATA_ERR_MEMORY;
        PRINT_MESG("FBXData::setJointsHierarchy: ERROR: no more memory.\n");
        return false;
    }
    return true;
}


//////////////////////////////////////////////////////////////////////////////////////////

/**
void  FBXData::addShell(MeshObjectData* meshdata, bool collider, SkinJointData* joints_data, tList* joints_template)

SHELL を追加する．データは全て複製する（呼び出し側は addShell() の後で meshdata と joints_data を解放する）．

<ul>
<li>joints_template (selectJointsFromXMLTemplate() の結果) の所有権はこのオブジェクトに移り，addShell() の中で解放する
  （SHELL を追加しない場合も解放する．this->joints_list 自体が渡された場合は解放しない）．joints_data は解放しない．</li>
<li>joints_data と joints_template が有効な場合は，スキンを持つ SHELL にする（_fbx_get_shell_joints()，_fbx_register_skin()）．
  重みは FBX 用の作業領域 (FBXWeightFacets) で選別し (正の値と SHELL のジョイントの添字だけ)，有効な重みの無い頂点は
  jbxl::FillEmptyWeights() で最も近い有効な重みを持つ頂点の重みにする（joints_data の FACET の weight_value は変更しない）．
  スキンのデータが不正な場合と，有効な重みを持つ頂点が無い場合は，警告を表示して静的な SHELL として追加する（不完全なスキンは出力しない）．</li>
<li>重みは SHELL のジョイントの順番の番号と，合計が 1 になるように正規化した値で保持する．作業領域は有効な影響の数に比例する．</li>
<li>setJointsHierarchy() で正規の階層が設定されている場合は，SHELL の階層がその部分集合として妥当なら正規の階層でスケルトンを統合する．</li>
<li>登録後，この SHELL が別々に作られたスケルトンの橋渡しになる場合は，共有と同じ条件でスケルトンを統合する (_fbx_merge_skeletons())．
  登録と統合の途中で例外が発生した場合は，スケルトンと SHELL のスキンを元に戻してから SHELL を取り除く．</li>
</ul>

@param  meshdata         SHELL のデータ
@param  collider         コライダーを付けるか
@param  joints_data      ジョイントのデータ．無い場合は NULL
@param  joints_template  ジョイントの連結情報．無い場合は NULL
*/
void  FBXData::addShell(MeshObjectData* meshdata, bool collider, SkinJointData* joints_data, tList* joints_template)
{
    //PRINT_MESG("FBXData::addShell: start\n");

    FBXListGuard list_guard(joints_template, this->joints_list);
    if (meshdata==NULL) return;

    if (this->affine_done) {
        PRINT_MESG("FBXData::addShell: ERROR: shells cannot be added after execAffineTrans(). the shell is skipped.\n");
        this->data_error = true;
        if (this->output_error==FBXDATA_ERR_NONE) this->output_error = FBXDATA_ERR_DATA;
        return;
    }

    bool pushed = false;
    struct ShellSkin { int skeleton; std::vector<int> joints; double skin[4][4];};
    struct SkinBackup { bool valid; std::vector<FBXSkeleton> skeletons; std::vector<ShellSkin> shells; SkinBackup(void) { valid = false;}};
    SkinBackup skin_backup;
    try {
        // スキン（ジョイントの検査と，重みの無い頂点の補完）
        std::vector<FBXSkeletonJoint> shell_joints;
        std::vector<int> joint_ids;
        double bind_shape[4][4];
        bool skinned = false;
        FBXWeightFacets wfacets;
        if (joints_data!=NULL) {
            if (joints_template==NULL) {
                PRINT_MESG("FBXData::addShell: WARNING: joints list is not available. the shell is output without skin.\n");
            }
            else if (!_fbx_get_shell_joints(joints_data, joints_template, shell_joints, joint_ids) ||
                     !_fbx_get_element_matrix(joints_data->bind_shape, bind_shape)) {
                PRINT_MESG("FBXData::addShell: WARNING: skin data is invalid. the shell is output without skin.\n");
            }
            else {
                long long valid = 0, filled = 0;
                int ret = wfacets.fill(meshdata->facet, joint_ids, valid, filled);
                if (ret<0) throw std::bad_alloc();
                if (ret>0) PRINT_MESG("FBXData::addShell: WARNING: no vertex in the shell has valid weights. the shell is output without skin.\n");
                else {
                    skinned = true;
                    if (filled>0) PRINT_MESG("FBXData::addShell: weights of %lld vertexes without valid weights are copied from the nearest vertexes.\n", filled);
                }
            }
        }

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

        long long no_weight = 0;    // 有効な重みの無い頂点の数（FBXWeightFacets::fill() が 0 を返した場合は 0 になる）
        MeshFacetNode* facet = meshdata->facet;
        while (facet!=NULL) {
            int chk = _fbx_check_facet(facet);
            if (chk==1) {
                PRINT_MESG("FBXData::addShell: Error: missmatch vertex and uvmap number! (%d != %d)\n", facet->num_vertex, facet->num_texcrd);
                facet = facet->next;
                continue;
            }
            if (chk==2) {
                PRINT_MESG("FBXData::addShell: WARNING: the facet has no valid geometry. the facet is skipped.\n");
                facet = facet->next;
                continue;
            }
            if (chk==3) {
                PRINT_MESG("FBXData::addShell: WARNING: the facet has an invalid index. the facet is skipped.\n");
                facet = facet->next;
                continue;
            }
            if (chk==4) {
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

            // 重み（FBXWeightFacets の作業領域から読む．SHELL のジョイント c の正の重みだけを持つ）
            if (skinned) {
                MeshFacetNode* wf = wfacets.find(facet);
                ArrayParam<int>* wv = (wf!=NULL && wf->num_vertex==facet->num_vertex) ? wf->weight_value : NULL;
                int nj = (int)joint_ids.size();
                FBX_TEST_POINT(12);
                fd.wstart.reserve(num + 1);
                for (size_t i=0; i<num; i++) {
                    if (fd.wjoint.size()>(size_t)0x7fffffff) throw std::length_error("FBXData::addShell: too many weights");
                    fd.wstart.push_back((int)fd.wjoint.size());
                    // (c, w) の組の並び (FBXWeightFacets を参照)
                    int n2 = (wv!=NULL) ? wv[i].get_size() : 0;
                    if (n2<=0 || (n2%2)!=0) { no_weight++; continue;}
                    long long total = 0;
                    bool bad = false;
                    for (int k=0; k<n2; k+=2) {
                        int c = wv[i].get_value(k), w = wv[i].get_value(k+1);
                        if (c<0 || c>=nj || w<=0) { bad = true; break;}
                        total += w;
                    }
                    if (bad || total<=0) { no_weight++; continue;}
                    for (int k=0; k<n2; k+=2) {
                        fd.wjoint.push_back(wv[i].get_value(k));
                        fd.wvalue.push_back((double)wv[i].get_value(k+1)/(double)total);
                    }
                }
                if (fd.wjoint.size()>(size_t)0x7fffffff) throw std::length_error("FBXData::addShell: too many weights");
                fd.wstart.push_back((int)fd.wjoint.size());
            }

            facet = facet->next;
        }
        if (shell.facets.empty()) {         // 形状の無い SHELL は追加しない
            freeAffineTrans(shell.affine);
            this->shells.pop_back();
            pushed = false;
        }
        else if (skinned) {
            // 出力する全ての頂点が有効な重みを持つこと（持たない頂点がある場合は不完全なスキンなので静的にする）
            double trans[4][4];
            _fbx_get_trans_matrix(shell.affine, trans);
            if (no_weight>0) {
                PRINT_MESG("FBXData::addShell: WARNING: %lld vertexes of %s have no valid weights. the shell is output without skin.\n", no_weight, shell.name.c_str());
            }
            // 正規の階層 (setJointsHierarchy()) が分かる場合は，SHELL の階層がその部分集合として妥当か調べる
            int tmpl_no = -1;
            if (this->joints_template_no>=0 && this->joints_template_no<(int)this->joints_templates.size()) {
                FBXSkeletonView view;
                for (int j=0; j<(int)shell_joints.size(); j++) view.joints.push_back(j);
                view.parent = _fbx_shell_parents(shell_joints);
                std::vector<FBXSkeletonView> views(1, view);
                std::vector<int> merged;
                if (_fbx_merge_hierarchy(shell_joints, views, &this->joints_templates[this->joints_template_no], merged)) {
                    tmpl_no = this->joints_template_no;
                }
                else {
                    PRINT_MESG("FBXData::addShell: WARNING: joint hierarchy of %s does not match the joints template. the template is not used for the shell.\n", shell.name.c_str());
                }
            }
            // スケルトンと SHELL のスキンの控え．登録とスケルトンの統合の途中で例外 (std::bad_alloc) が発生した場合は，
            // catch で元に戻してから SHELL を取り除く（既存のスケルトンと SHELL を変更しない）．スケルトンが無い場合は不要
            if (!this->skeletons.empty()) {
                skin_backup.skeletons = this->skeletons;
                skin_backup.shells.resize(this->shells.size());
                for (size_t k=0; k<this->shells.size(); k++) {
                    skin_backup.shells[k].skeleton = this->shells[k].skeleton;
                    skin_backup.shells[k].joints   = this->shells[k].joints;
                    memcpy(skin_backup.shells[k].skin, this->shells[k].skin, sizeof(this->shells[k].skin));
                }
                skin_backup.valid = true;
            }
            if (no_weight>0 || !_fbx_register_skin(this->skeletons, shell_joints, bind_shape, trans, shell, this->joints_templates, tmpl_no)) {
                PRINT_MESG("FBXData::addShell: WARNING: skin of %s cannot be registered. the shell is output without skin.\n", shell.name.c_str());
                for (size_t f=0; f<shell.facets.size(); f++) {
                    shell.facets[f].wstart.clear();
                    shell.facets[f].wjoint.clear();
                    shell.facets[f].wvalue.clear();
                }
            }
            else {
                this->has_joints = true;
                // 後から登録した SHELL が，別々に作られたスケルトンの橋渡しになる場合は統合する
                if (_fbx_bridge_skeletons(this->skeletons, this->shells, this->joints_templates)>0) {
                    PRINT_MESG("FBXData::addShell: skeletons are merged through the joints of %s.\n", shell.name.c_str());
                }
            }
        }
    }
    catch (std::exception& e) {
        // メモリ不足や要素数の上限の超過．スケルトンと SHELL のスキンを元に戻し，追加中の SHELL を取り除き，outputFile() で失敗を返す
        if (skin_backup.valid) {
            this->skeletons.swap(skin_backup.skeletons);
            for (size_t k=0; k<this->shells.size() && k<skin_backup.shells.size(); k++) {
                this->shells[k].skeleton = skin_backup.shells[k].skeleton;
                this->shells[k].joints.swap(skin_backup.shells[k].joints);
                memcpy(this->shells[k].skin, skin_backup.shells[k].skin, sizeof(this->shells[k].skin));
            }
        }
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
static bool  _fbx_normal_matrix(const double cof[3][3], Vector<double>& vn)

スキンを持つ SHELL の法線の変換．cof は頂点の変換の線形部分 A の余因子行列に det(A) の符号を掛けたもの (A^-T の正の定数倍)．
A が特異な場合も定義できる．det(A)<0 の場合は execAffineTrans() で三角形の頂点の順番を逆にする．

@retval true  変換した法線 (長さ 1)
@retval false 有効な法線が得られない (vn は (0,0,0))
*/
static bool  _fbx_normal_matrix(const double cof[3][3], Vector<double>& vn)
{
    double len0 = sqrt(vn.x*vn.x + vn.y*vn.y + vn.z*vn.z);
    Vector<double> nv(cof[0][0]*vn.x + cof[0][1]*vn.y + cof[0][2]*vn.z,
                      cof[1][0]*vn.x + cof[1][1]*vn.y + cof[1][2]*vn.z,
                      cof[2][0]*vn.x + cof[2][1]*vn.y + cof[2][2]*vn.z);
    double len = sqrt(nv.x*nv.x + nv.y*nv.y + nv.z*nv.z);
    if (std::isfinite(len0) && std::isfinite(len) && len0>Zero_Eps && len>Zero_Eps*len0) {
        vn = nv/len;
        return true;
    }
    vn = Vector<double>(0.0, 0.0, 0.0);
    return false;
}


/// 行列 m の線形部分の余因子行列に det の符号を掛け，最大成分の絶対値で割ったものを cof に返す．mirror には det<0 かを返す
static void  _fbx_cofactor_matrix(const double m[4][4], double cof[3][3], bool& mirror)
{
    cof[0][0] =   m[1][1]*m[2][2] - m[1][2]*m[2][1];
    cof[0][1] = -(m[1][0]*m[2][2] - m[1][2]*m[2][0]);
    cof[0][2] =   m[1][0]*m[2][1] - m[1][1]*m[2][0];
    cof[1][0] = -(m[0][1]*m[2][2] - m[0][2]*m[2][1]);
    cof[1][1] =   m[0][0]*m[2][2] - m[0][2]*m[2][0];
    cof[1][2] = -(m[0][0]*m[2][1] - m[0][1]*m[2][0]);
    cof[2][0] =   m[0][1]*m[1][2] - m[0][2]*m[1][1];
    cof[2][1] = -(m[0][0]*m[1][2] - m[0][2]*m[1][0]);
    cof[2][2] =   m[0][0]*m[1][1] - m[0][1]*m[1][0];
    double det = m[0][0]*cof[0][0] + m[0][1]*cof[0][1] + m[0][2]*cof[0][2];
    mirror = (det<0.0);
    double mx = 0.0;
    for (int i=0; i<3; i++) for (int j=0; j<3; j++) if (fabs(cof[i][j])>mx) mx = fabs(cof[i][j]);
    if (!std::isfinite(mx) || mx<=0.0) mx = 1.0;        // 有限でない場合は _fbx_normal_matrix() で無効な法線になる
    if (mirror) mx = -mx;
    for (int i=0; i<3; i++) for (int j=0; j<3; j++) cof[i][j] /= mx;
}


/**
Vector<double>  FBXData::execAffineTrans(void)

FBXデータの 原点縮退変換を行う．
no_offset が trueの場合，データの中心を原点に戻し，実際の位置をオフセットで返す．

<ul>
<li>頂点に SHELL の変換を焼き込む．法線は _fbx_normal_trans() で変換する（平行移動は適用しない）．
  スキンを持つ SHELL は，SHELL の変換の代わりに skin (Armature * X * bind_shape) を焼き込み，法線は余因子行列で変換する
  (_fbx_normal_matrix())．スケルトンの Armature と skin も中心を引いた座標にする．
  鏡映 (det(S)<0) の場合は三角形の頂点の順番を逆にする（glTF の読み込み側と同じく，面の表を法線の側にする）．</li>
<li>有効な法線が無い頂点は，その頂点を含む最初の退化していない三角形の面の法線にする．それも無い場合は (0,0,1)．</li>
<li>変換後の頂点が有限でない (UE 用の 100倍も含む) FACET は取り除く．FACET が無くなった SHELL も取り除く．</li>
<li>途中で例外 (メモリ不足等) が起きた場合は，データが途中まで変換されているので，data_error と output_error を設定して
  (0,0,0) を返す．その後の outputFile() は失敗を返し，途中まで変換したデータを出力しない．execAffineTrans() を再び
  呼んでも変換しない (二重の変換をしない)．affine_done は正常に終わった場合だけ true になる．</li>
<li>data_error が既に設定されている場合は何もしない．</li>
</ul>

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

    for (size_t k=0; k<this->skeletons.size(); k++) {
        this->skeletons[k].armature[0][3] -= center.x;
        this->skeletons[k].armature[1][3] -= center.y;
        this->skeletons[k].armature[2][3] -= center.z;
    }

    for (size_t s=0; s<this->shells.size(); s++) {
        FBXShellData& shell = this->shells[s];
        AffineTrans<double>* affine = shell.affine;
        bool mirror = false;
        bool skinned = (shell.skeleton>=0);
        Vector<double> cof(1.0, 1.0, 1.0);
        double cofm[3][3];
        if (skinned) {
            shell.skin[0][3] -= center.x;
            shell.skin[1][3] -= center.y;
            shell.skin[2][3] -= center.z;
            _fbx_cofactor_matrix(shell.skin, cofm, mirror);
        }
        else {
            cof = _fbx_cofactor_scale(affine, mirror);
        }
        size_t f = 0;
        while (f<shell.facets.size()) {
            FBXFacetData& fd = shell.facets[f];
            size_t num = fd.vertex.size()/3;
            bool finite = true;
            FBX_TEST_POINT(20);
            for (size_t i=0; i<num; i++) {
                Vector<double> vv(fd.vertex[i*3], fd.vertex[i*3+1], fd.vertex[i*3+2]);
                Vector<double> vn(fd.normal[i*3], fd.normal[i*3+1], fd.normal[i*3+2]);
                if (skinned) {
                    const double (*m)[4] = shell.skin;
                    vv = Vector<double>(m[0][0]*vv.x + m[0][1]*vv.y + m[0][2]*vv.z + m[0][3],
                                        m[1][0]*vv.x + m[1][1]*vv.y + m[1][2]*vv.z + m[1][3],
                                        m[2][0]*vv.x + m[2][1]*vv.y + m[2][2]*vv.z + m[2][3]);    // 中心は引いてある
                    _fbx_normal_matrix(cofm, vn);                   // 無効な法線は (0,0,0) になる
                }
                else {
                    if (affine!=NULL) vv = affine->execTrans(vv);
                    vv = vv - center;
                    _fbx_normal_trans(affine, cof, vn);             // 無効な法線は (0,0,0) になる
                }
                if (!std::isfinite(vv.x*100.0) || !std::isfinite(vv.y*100.0) || !std::isfinite(vv.z*100.0)) finite = false;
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


//////////////////////////////////////////////////////////////////////////////////////////
// スケルトンの出力の補助関数
//
// FBX の Model の変換は，回転のピボット等が既定値（0）の場合 T * R * S．R は RotationOrder が既定 (eEulerXYZ) の場合
// Rz * Ry * Rx（X 軸の回転を最初に適用する．角度は度）．InheritType = 1 (RSrs) では子の大域変換 = 親の大域変換 * 子の局所変換．
// （ufbx 0.25.0 の ufbx.h/ufbx.c の UFBX_ROTATION_ORDER_XYZ と UFBX_INHERIT_MODE_NORMAL，InheritType の解釈で確認した）

/// 行列 m (アフィン変換) を出力の座標系にする．Unity: (x, z, -y)，UE: 100倍（線形部分はそのまま，並進だけ 100倍）
static void  _fbx_engine_matrix(int engine, const double m[4][4], double o[4][4])
{
    double t[4][4];
    memcpy(t, m, sizeof(t));
    if (engine==JBXL_3D_ENGINE_UNITY) {
        // C = [[1,0,0],[0,0,1],[0,-1,0]]，o = C * m * C^T
        static const double c[3][3] = {{1.0, 0.0, 0.0}, {0.0, 0.0, 1.0}, {0.0, -1.0, 0.0}};
        double cm[3][4];
        for (int i=0; i<3; i++) for (int j=0; j<4; j++) cm[i][j] = c[i][0]*m[0][j] + c[i][1]*m[1][j] + c[i][2]*m[2][j];
        for (int i=0; i<3; i++) {
            for (int j=0; j<3; j++) t[i][j] = cm[i][0]*c[j][0] + cm[i][1]*c[j][1] + cm[i][2]*c[j][2];
            t[i][3] = cm[i][3];
        }
    }
    else if (engine==JBXL_3D_ENGINE_UE) {
        for (int i=0; i<3; i++) t[i][3] = m[i][3]*100.0;
    }
    t[3][0] = t[3][1] = t[3][2] = 0.0;
    t[3][3] = 1.0;
    memcpy(o, t, sizeof(t));
}


/**
static bool  _fbx_decompose_matrix(const double m[4][4], double trs[9])

アフィン変換の行列を Lcl Translation (trs[0-2])，Lcl Rotation (trs[3-5]．度．eEulerXYZ)，Lcl Scaling (trs[6-8]) に分解する．
回転は GLTFDataTool の _decompose_matrix4() と同じ方法で求めた四元数を，回転行列 Rz*Ry*Rx のオイラー角にする．
3x3 部分にせん断がある場合は false（近似値を返す．呼び出し側は _fbx_compose_matrix() で実際の行列を求めて使う）．
*/
static bool  _fbx_decompose_matrix(const double m[4][4], double trs[9])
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
    double qn = sqrt(qw*qw + qx*qx + qy*qy + qz*qz);
    if (!(qn>=JBXL_EPS)) { qw = 1.0; qx = qy = qz = 0.0; qn = 1.0;}
    qw /= qn; qx /= qn; qy /= qn; qz /= qn;

    // 四元数の回転行列 r
    double r[3][3];
    r[0][0] = 1.0 - 2.0*(qy*qy + qz*qz); r[0][1] = 2.0*(qx*qy - qz*qw);       r[0][2] = 2.0*(qx*qz + qy*qw);
    r[1][0] = 2.0*(qx*qy + qz*qw);       r[1][1] = 1.0 - 2.0*(qx*qx + qz*qz); r[1][2] = 2.0*(qy*qz - qx*qw);
    r[2][0] = 2.0*(qx*qz - qy*qw);       r[2][1] = 2.0*(qy*qz + qx*qw);       r[2][2] = 1.0 - 2.0*(qx*qx + qy*qy);

    // r = Rz(z) * Ry(y) * Rx(x) のオイラー角
    double sy = -r[2][0];
    if (sy>1.0) sy = 1.0;
    if (sy<-1.0) sy = -1.0;
    double ax, ay, az;
    ay = asin(sy);
    if (fabs(r[2][0])<1.0 - 1.0e-12) {
        ax = atan2(r[2][1], r[2][2]);
        az = atan2(r[1][0], r[0][0]);
    }
    else {      // ジンバルロック (cos(y) = 0)．z = 0 とする
        az = 0.0;
        ax = atan2(-r[1][2], r[1][1]);
    }
    trs[3] = ax*180.0/PI;
    trs[4] = ay*180.0/PI;
    trs[5] = az*180.0/PI;
    trs[6] = s[0]; trs[7] = s[1]; trs[8] = s[2];
    return orthogonal;
}


/// Lcl Translation, Lcl Rotation (度．eEulerXYZ), Lcl Scaling から局所変換の行列 T * Rz * Ry * Rx * S を作る
static void  _fbx_compose_matrix(const double trs[9], double m[4][4])
{
    double ax = trs[3]*PI/180.0, ay = trs[4]*PI/180.0, az = trs[5]*PI/180.0;
    double cx = cos(ax), sx = sin(ax), cy = cos(ay), sy = sin(ay), cz = cos(az), sz = sin(az);
    double r[3][3];
    r[0][0] = cy*cz; r[0][1] = sx*sy*cz - cx*sz; r[0][2] = cx*sy*cz + sx*sz;
    r[1][0] = cy*sz; r[1][1] = sx*sy*sz + cx*cz; r[1][2] = cx*sy*sz - sx*cz;
    r[2][0] = -sy;   r[2][1] = sx*cy;            r[2][2] = cx*cy;
    for (int i=0; i<3; i++) {
        for (int j=0; j<3; j++) m[i][j] = r[i][j]*trs[6+j];
        m[i][3] = trs[i];
    }
    m[3][0] = m[3][1] = m[3][2] = 0.0;
    m[3][3] = 1.0;
}


/// FBX の行列の配列（列優先．[12],[13],[14] が並進）
static std::vector<double>  _fbx_matrix_array(const double m[4][4])
{
    std::vector<double> a(16);
    for (int c=0; c<4; c++) for (int r=0; r<4; r++) a[c*4+r] = m[r][c];
    return a;
}


/// ジョイントの名前の前後の " を除く
static std::string  _fbx_joint_name(const std::string& name)
{
    if (name.size()>=2 && name[0]=='"' && name[name.size()-1]=='"') return name.substr(1, name.size()-2);
    return name;
}


/// 出力するスケルトンのデータ（output_fbx() の中で使う）
struct  FBXSkeletonOut
{
    bool        used;                       ///< スキンを持つ SHELL から参照されている
    long long   arm_model, arm_attr;        ///< Armature の Model と NodeAttribute の ID
    double      arm_trs[9];
    double      arm_mtx[4][4];              ///< Armature の実際の大域変換（出力した TRS から作った行列）
    std::vector<int>       parent;          ///< 親のジョイントのインデックス．無い場合は -1（Armature の子）
    std::vector<int>       order;           ///< 親が先になる順番
    std::vector<long long> model, attr;     ///< ジョイントの Model と NodeAttribute の ID
    std::vector<std::vector<double> > trs;  ///< ジョイントの局所変換 (9)
    std::vector<std::vector<double> > link; ///< ジョイントの実際の大域変換 (TransformLink．16．列優先)
    FBXSkeletonOut(void) : used(false), arm_model(0), arm_attr(0) {
        for (int i=0; i<9; i++) arm_trs[i] = 0.0;
        for (int i=0; i<4; i++) for (int j=0; j<4; j++) arm_mtx[i][j] = (i==j) ? 1.0 : 0.0;
    }
};


}   // namespace

/**
bool  FBXData::output_fbx(FILE* fp, const char* tex_dirn)

FBX 7.4 のバイナリ形式でデータを書き出す．

<ul>
<li>頂点はワールド座標（execAffineTrans() の後）．エンジン毎に OBJData と同じ座標変換を行い，GlobalSettings に軸と単位を設定する．
  <ul>
  <li>Unity: (x, z, -y)，Y-up，メートル（UnitScaleFactor = 100）</li>
  <li>UE:    (x*100, y*100, z*100)，Z-up，センチメートル（UnitScaleFactor = 1）</li>
  <li>その他: (x, y, z)，Z-up，メートル（UnitScaleFactor = 100）</li>
  </ul>
</li>
<li>SHELL 毎に Model と Geometry を作る．Geometry には SHELL の全ての FACET を入れ，FACET のマテリアルを
  LayerElementMaterial (ByPolygon) で指定する．法線は ByPolygonVertex，UV は ByPolygonVertex (IndexToDirect)．</li>
<li>マテリアルは ID 毎に1つ，テクスチャはファイル名毎に1つ作る（Texture と Video）．</li>

<li>データの大きさは，ノードを作る前に見積もり，ノードを作った後に正確に検査する．上限を越える場合は何も書き込まない．</li>
</ul>

@param  fp        出力先．この関数では閉じない
@param  tex_dirn  テクスチャのディレクトリ（FBX ファイルからの相対パス）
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
            // Vertices 24, UV 16 (頂点毎)，PolygonVertexIndex 4, Normals 24, UVIndex 4 (三角形の頂点毎)，Materials 4 (三角形毎)，
            // スキンの Indexes 4, Weights 8 (重み毎)
            estimate += nv*40 + ni*32 + (ni/3)*4 + (unsigned long long)fd.wjoint.size()*12;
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

    // スケルトン（スキンを持つ SHELL がある場合）．出力する TRS と，それから作った実際の大域変換を求める
    std::vector<FBXSkeletonOut> skl_out(this->skeletons.size());
    long long num_skin = 0, num_cluster = 0, num_arm = 0, num_bone = 0;
    for (size_t s=0; s<this->shells.size(); s++) {
        int k = this->shells[s].skeleton;
        if (k<0) continue;
        if (k>=(int)this->skeletons.size()) {
            this->output_error = FBXDATA_ERR_DATA;
            return false;
        }
        skl_out[k].used = true;
        num_skin++;
        num_cluster += (long long)this->shells[s].joints.size();
    }
    for (size_t k=0; k<this->skeletons.size(); k++) {
        FBXSkeletonOut& so = skl_out[k];
        if (!so.used) continue;
        const FBXSkeleton& skeleton = this->skeletons[k];
        int njnt = (int)skeleton.joints.size();
        num_arm++;
        num_bone += njnt;
        FBX_TEST_POINT(31);

        // 親のインデックス．階層は _fbx_register_skin() で統合・検査済み．ここで親が見つからない，または循環する場合は
        // 内部の不整合なので，親を黙って切り離さずに出力をエラーにする
        so.parent.assign(njnt, -1);
        for (int j=0; j<njnt; j++) {
            if (skeleton.joints[j].parent.empty()) continue;
            for (int m=0; m<njnt; m++) {
                if (m!=j && skeleton.joints[m].name==skeleton.joints[j].parent) { so.parent[j] = m; break;}
            }
            if (so.parent[j]<0) {
                PRINT_MESG("FBXData::output_fbx: ERROR: parent of joint %s is not found.\n", skeleton.joints[j].name.c_str());
                this->output_error = FBXDATA_ERR_DATA;
                return false;
            }
        }
        for (int j=0; j<njnt; j++) {
            int p = so.parent[j];
            int cnt = 0;
            while (p>=0 && cnt<=njnt) { p = so.parent[p]; cnt++;}
            if (cnt>njnt) {
                PRINT_MESG("FBXData::output_fbx: ERROR: joint hierarchy has a cycle (%s).\n", skeleton.joints[j].name.c_str());
                this->output_error = FBXDATA_ERR_DATA;
                return false;
            }
        }
        // 親が先になる順番（深さの順）
        std::vector<int> depth(njnt, 0);
        int maxd = 0;
        for (int j=0; j<njnt; j++) {
            for (int p=so.parent[j]; p>=0; p=so.parent[p]) depth[j]++;
            if (depth[j]>maxd) maxd = depth[j];
        }
        for (int d=0; d<=maxd; d++) for (int j=0; j<njnt; j++) if (depth[j]==d) so.order.push_back(j);

        // Armature
        double ideal[4][4], inv[4][4], local[4][4];
        _fbx_engine_matrix(this->engine, skeleton.armature, ideal);
        if (!_fbx_decompose_matrix(ideal, so.arm_trs)) {
            PRINT_MESG("FBXData::output_fbx: WARNING: armature matrix has shear. it is approximated.\n");
        }
        _fbx_compose_matrix(so.arm_trs, so.arm_mtx);
        bool arm_ok = _fbx_mtx_affine(so.arm_mtx);
        for (int i=0; i<9; i++) if (!std::isfinite(so.arm_trs[i])) arm_ok = false;
        if (!arm_ok) {
            PRINT_MESG("FBXData::output_fbx: ERROR: armature matrix is not finite.\n");
            this->output_error = FBXDATA_ERR_DATA;
            return false;
        }

        // ジョイント．局所変換 = (親の実際の大域変換)^-1 * (ジョイントの大域変換)．TransformLink は実際の大域変換
        so.trs.assign(njnt, std::vector<double>(9, 0.0));
        so.link.assign(njnt, std::vector<double>());
        std::vector<std::vector<double> > act(njnt, std::vector<double>(16, 0.0));     // 実際の大域変換 (行優先)
        for (size_t o=0; o<so.order.size(); o++) {
            int j = so.order[o];
            double pmtx[4][4], gmtx[4][4], amtx[4][4];
            if (so.parent[j]>=0) memcpy(pmtx, &act[so.parent[j]][0], sizeof(pmtx));
            else                 memcpy(pmtx, so.arm_mtx, sizeof(pmtx));
            _fbx_mtx_mul(skeleton.armature, skeleton.joints[j].mtx, gmtx);
            _fbx_engine_matrix(this->engine, gmtx, ideal);
            if (!_fbx_mtx_inv(pmtx, inv)) {
                PRINT_MESG("FBXData::output_fbx: ERROR: matrix of the parent of joint %s is singular.\n", skeleton.joints[j].name.c_str());
                this->output_error = FBXDATA_ERR_DATA;
                return false;
            }
            _fbx_mtx_mul(inv, ideal, local);
            double trs[9];
            if (!_fbx_decompose_matrix(local, trs)) {
                PRINT_MESG("FBXData::output_fbx: WARNING: local matrix of joint %s has shear. it is approximated.\n", skeleton.joints[j].name.c_str());
            }
            _fbx_compose_matrix(trs, local);
            _fbx_mtx_mul(pmtx, local, amtx);
            if (!_fbx_mtx_affine(amtx) || !_fbx_mtx_inv(amtx, inv)) {
                PRINT_MESG("FBXData::output_fbx: ERROR: matrix of joint %s is not finite or singular.\n", skeleton.joints[j].name.c_str());
                this->output_error = FBXDATA_ERR_DATA;
                return false;
            }
            for (int i=0; i<9; i++) {
                if (!std::isfinite(trs[i])) {
                    PRINT_MESG("FBXData::output_fbx: ERROR: local transform of joint %s is not finite.\n", skeleton.joints[j].name.c_str());
                    this->output_error = FBXDATA_ERR_DATA;
                    return false;
                }
                so.trs[j][i] = trs[i];
            }
            memcpy(&act[j][0], amtx, sizeof(amtx));
            so.link[j] = _fbx_matrix_array(amtx);
        }
    }

    // Definitions（個数は見積もりで 4GB 未満に制限されているが，int に収まることを確認する）
    long long num_shell = (long long)this->shells.size();
    long long num_mat   = (long long)mat_order.size();
    long long num_tex   = (long long)tex_order.size();
    long long num_all   = 1 + num_shell*2 + num_mat + num_tex*2;
    if (num_skin>0) num_all += (num_arm + num_bone)*2 + num_skin + num_cluster + 1;
    if (num_all>0x7fffffffLL) {
        this->output_error = FBXDATA_ERR_SIZE;
        return false;
    }
    FBXNode& defs = root.add("Definitions");
    defs.add("Version").I(100);
    defs.add("Count").I((int)num_all);
    defs.add("ObjectType").S("GlobalSettings").add("Count").I(1);
    defs.add("ObjectType").S("Model").add("Count").I((int)(num_shell + num_arm + num_bone));
    defs.add("ObjectType").S("Geometry").add("Count").I((int)num_shell);
    if (num_skin>0) {
        defs.add("ObjectType").S("NodeAttribute").add("Count").I((int)(num_arm + num_bone));
        defs.add("ObjectType").S("Deformer").add("Count").I((int)(num_skin + num_cluster));
        defs.add("ObjectType").S("Pose").add("Count").I(1);
    }
    if (num_mat>0) defs.add("ObjectType").S("Material").add("Count").I((int)num_mat);
    if (num_tex>0) {
        defs.add("ObjectType").S("Texture").add("Count").I((int)num_tex);
        defs.add("ObjectType").S("Video").add("Count").I((int)num_tex);
    }

    FBXNode& objs = root.add("Objects");
    FBXNode  conns("Connections");

    // Model と Geometry
    std::vector<long long> shell_model(this->shells.size()), shell_geom(this->shells.size());
    std::vector<std::vector<std::vector<int> > >    cl_index(this->shells.size());     // スキンの Cluster 毎の Indexes
    std::vector<std::vector<std::vector<double> > > cl_weight(this->shells.size());    // スキンの Cluster 毎の Weights
    for (size_t s=0; s<this->shells.size(); s++) {
        const FBXShellData& shell = this->shells[s];
        long long model_id = next_id++;
        long long geom_id  = next_id++;
        shell_model[s] = model_id;
        shell_geom[s]  = geom_id;
        bool skinned = (shell.skeleton>=0);
        if (skinned) {
            cl_index[s].resize(shell.joints.size());
            cl_weight[s].resize(shell.joints.size());
        }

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
            // スキンの重み．Cluster の Indexes は SHELL の通し番号の頂点 (base + i)．
            // 全ての頂点が 1つ以上の正の有限な重みを持ち，合計が 1 であること (addShell() で保証する．不整合は内部のエラー)
            if (skinned) {
                if (fd.wstart.size()!=num+1 || fd.wjoint.size()!=fd.wvalue.size()) {
                    PRINT_MESG("FBXData::output_fbx: ERROR: weights of %s are inconsistent.\n", shell.name.c_str());
                    this->output_error = FBXDATA_ERR_DATA;
                    return false;
                }
                for (size_t i=0; i<num; i++) {
                    int ws = fd.wstart[i], we = fd.wstart[i+1];
                    if (ws<0 || we<=ws || (size_t)we>fd.wjoint.size()) {
                        PRINT_MESG("FBXData::output_fbx: ERROR: a vertex of %s has no weights.\n", shell.name.c_str());
                        this->output_error = FBXDATA_ERR_DATA;
                        return false;
                    }
                    double sum = 0.0;
                    for (int k=ws; k<we; k++) {
                        int c = fd.wjoint[k];
                        if (c<0 || c>=(int)shell.joints.size() || !std::isfinite(fd.wvalue[k]) || !(fd.wvalue[k]>0.0)) {
                            PRINT_MESG("FBXData::output_fbx: ERROR: a weight of %s is invalid.\n", shell.name.c_str());
                            this->output_error = FBXDATA_ERR_DATA;
                            return false;
                        }
                        sum += fd.wvalue[k];
                        cl_index[s][c].push_back((int)(base + (long long)i));
                        cl_weight[s][c].push_back(fd.wvalue[k]);
                    }
                    if (!(fabs(sum - 1.0)<=1.0e-9)) {
                        PRINT_MESG("FBXData::output_fbx: ERROR: weights of a vertex of %s are not normalized.\n", shell.name.c_str());
                        this->output_error = FBXDATA_ERR_DATA;
                        return false;
                    }
                }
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

    // スケルトン（Armature は Null，ジョイントは LimbNode の Model と NodeAttribute），スキン（Skin と Cluster），BindPose．
    // Cluster の TransformLink はジョイントの実際の大域変換，Transform は TransformLink^-1 * (メッシュの大域変換 = 単位行列)
    if (num_skin>0) {
        char sname[32];
        int  arm_no = 0;
        for (size_t k=0; k<this->skeletons.size(); k++) {
            FBXSkeletonOut& so = skl_out[k];
            if (!so.used) continue;
            const FBXSkeleton& skeleton = this->skeletons[k];
            int njnt = (int)skeleton.joints.size();
            arm_no++;
            if (arm_no==1) snprintf(sname, sizeof(sname), "Armature");
            else           snprintf(sname, sizeof(sname), "Armature_%d", arm_no);
            so.arm_model = next_id++;
            so.arm_attr  = next_id++;
            so.model.resize(njnt);
            so.attr.resize(njnt);
            for (int j=0; j<njnt; j++) { so.model[j] = next_id++; so.attr[j] = next_id++;}

            FBXNode& aa = objs.add("NodeAttribute");
            aa.L(so.arm_attr).S(_fbx_name(sname, "NodeAttribute")).S("Null");
            aa.add("TypeFlags").S("Null");
            FBXNode& am = objs.add("Model");
            am.L(so.arm_model).S(_fbx_name(sname, "Model")).S("Null");
            am.add("Version").I(232);
            FBXNode& amp = am.add("Properties70");
            amp.P("InheritType", "enum", "", "").I(1);
            amp.P("DefaultAttributeIndex", "int", "Integer", "").I(0);
            amp.P("Lcl Translation", "Lcl Translation", "", "A").D(so.arm_trs[0]).D(so.arm_trs[1]).D(so.arm_trs[2]);
            amp.P("Lcl Rotation", "Lcl Rotation", "", "A").D(so.arm_trs[3]).D(so.arm_trs[4]).D(so.arm_trs[5]);
            amp.P("Lcl Scaling", "Lcl Scaling", "", "A").D(so.arm_trs[6]).D(so.arm_trs[7]).D(so.arm_trs[8]);
            am.add("MultiLayer").I(0);
            am.add("MultiTake").I(0);
            am.add("Shading").C(true);
            am.add("Culling").S("CullingOff");
            conns.add("C").S("OO").L(so.arm_attr).L(so.arm_model);
            conns.add("C").S("OO").L(so.arm_model).L(0);

            for (size_t o=0; o<so.order.size(); o++) {
                int j = so.order[o];
                std::string jname = _fbx_joint_name(skeleton.joints[j].name);
                FBXNode& ja = objs.add("NodeAttribute");
                ja.L(so.attr[j]).S(_fbx_name(jname, "NodeAttribute")).S("LimbNode");
                ja.add("TypeFlags").S("Skeleton");
                FBXNode& jm = objs.add("Model");
                jm.L(so.model[j]).S(_fbx_name(jname, "Model")).S("LimbNode");
                jm.add("Version").I(232);
                FBXNode& jp = jm.add("Properties70");
                const std::vector<double>& t = so.trs[j];
                jp.P("InheritType", "enum", "", "").I(1);
                jp.P("DefaultAttributeIndex", "int", "Integer", "").I(0);
                jp.P("Lcl Translation", "Lcl Translation", "", "A").D(t[0]).D(t[1]).D(t[2]);
                jp.P("Lcl Rotation", "Lcl Rotation", "", "A").D(t[3]).D(t[4]).D(t[5]);
                jp.P("Lcl Scaling", "Lcl Scaling", "", "A").D(t[6]).D(t[7]).D(t[8]);
                jm.add("MultiLayer").I(0);
                jm.add("MultiTake").I(0);
                jm.add("Shading").C(true);
                jm.add("Culling").S("CullingOff");
                conns.add("C").S("OO").L(so.attr[j]).L(so.model[j]);
                conns.add("C").S("OO").L(so.model[j]).L(so.parent[j]>=0 ? so.model[so.parent[j]] : so.arm_model);
            }
        }

        for (size_t s=0; s<this->shells.size(); s++) {
            const FBXShellData& shell = this->shells[s];
            if (shell.skeleton<0) continue;
            const FBXSkeleton&    skeleton = this->skeletons[shell.skeleton];
            const FBXSkeletonOut& so       = skl_out[shell.skeleton];
            long long skin_id = next_id++;
            FBXNode& sk = objs.add("Deformer");
            sk.L(skin_id).S(_fbx_name(shell.name, "Deformer")).S("Skin");
            sk.add("Version").I(101);
            sk.add("Link_DeformAcuracy").D(50.0);
            sk.add("SkinningType").S("Linear");
            conns.add("C").S("OO").L(skin_id).L(shell_geom[s]);
            for (size_t c=0; c<shell.joints.size(); c++) {
                int j = shell.joints[c];
                if (j<0 || j>=(int)skeleton.joints.size()) {
                    this->output_error = FBXDATA_ERR_DATA;
                    return false;
                }
                double link[4][4], tinv[4][4];
                for (int cc=0; cc<4; cc++) for (int r=0; r<4; r++) link[r][cc] = so.link[j][cc*4+r];
                if (!_fbx_mtx_inv(link, tinv)) {
                    this->output_error = FBXDATA_ERR_DATA;
                    return false;
                }
                long long cl_id = next_id++;
                FBXNode& cl = objs.add("Deformer");
                cl.L(cl_id).S(_fbx_name(_fbx_joint_name(skeleton.joints[j].name), "SubDeformer")).S("Cluster");
                cl.add("Version").I(100);
                cl.add("UserData").S("").S("");
                cl.add("Indexes").Iarray(cl_index[s][c]);
                cl.add("Weights").Darray(cl_weight[s][c]);
                cl.add("Transform").Darray(_fbx_matrix_array(tinv));
                cl.add("TransformLink").Darray(so.link[j]);
                conns.add("C").S("OO").L(cl_id).L(skin_id);
                conns.add("C").S("OO").L(so.model[j]).L(cl_id);
            }
        }

        // BindPose（スキンを持つメッシュの Model，Armature，ジョイントの大域変換）
        double ident[4][4];
        _fbx_mtx_identity(ident);
        std::vector<double> ident_a = _fbx_matrix_array(ident);
        FBXNode& pose = objs.add("Pose");
        pose.L(next_id++).S(_fbx_name("BindPose", "Pose")).S("BindPose");
        pose.add("Type").S("BindPose");
        pose.add("Version").I(100);
        pose.add("NbPoseNodes").I((int)(num_skin + num_arm + num_bone));
        for (size_t s=0; s<this->shells.size(); s++) {
            if (this->shells[s].skeleton<0) continue;
            FBXNode& pn = pose.add("PoseNode");
            pn.add("Node").L(shell_model[s]);
            pn.add("Matrix").Darray(ident_a);
        }
        for (size_t k=0; k<this->skeletons.size(); k++) {
            const FBXSkeletonOut& so = skl_out[k];
            if (!so.used) continue;
            FBXNode& pa = pose.add("PoseNode");
            pa.add("Node").L(so.arm_model);
            pa.add("Matrix").Darray(_fbx_matrix_array(so.arm_mtx));
            for (size_t o=0; o<so.order.size(); o++) {
                int j = so.order[o];
                FBXNode& pn = pose.add("PoseNode");
                pn.add("Node").L(so.model[j]);
                pn.add("Matrix").Darray(so.link[j]);
            }
        }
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

