/**
@brief    三角形ポリゴンの頂点，法線，UV，スキンの重みを持つ基本データのクラスの実装
@file     ContourBaseData.cpp

ContourTriData，ContourBaseData，TriPolygonData，SkinJointData の確保，解放，複製，拡大縮小，移動，回転と，
TriPolygonData の配列の複製，結合，解放を行う．
*/

#include "ContourBaseData.h"


using namespace jbxl;


///////////////////////////////////////////////////////////////////////////////////////////////
// ContourTriIndex
//

void  ContourTriIndex::set(int w1, int w2, int w3, int m1, int m2, int m3, int u1, int u2, int u3)
{
     v1 = w1;  v2 = w2;  v3 = w3;
     n1 = m1;  n2 = m2;  n3 = m3;
    uv1 = u1; uv2 = u2, uv3 = u3;
}


void  ContourTriIndex::mlt_set(int d1, int d2, int d3)
{
     v1 = d1;  v2 = d2;  v3 = d3;
     n1 = d1;  n2 = d2;  n3 = d3;
    uv1 = d1; uv2 = d2, uv3 = d3;
}


///////////////////////////////////////////////////////////////////////////////////////////////
// ContourTriData
//

void  ContourTriData::init(void)
{
    contourNum = 0;

    v1.init();
    v2.init();
    v3.init();
    n1.init();
    n2.init();
    n3.init();
    uv1.init();
    uv2.init();
    uv3.init();
    //w1.init();
    //w2.init();
    //w3.init();
}


void  ContourTriData::free(void)
{
    contourNum = 0;

    //w1.free();
    //w2.free();
    //w3.free();
}


void  ContourTriData::execScale(double x, double y, double z)
{
    v1.x *= x;
    v1.y *= y;
    v1.z *= z;
    v2.x *= x;
    v2.y *= y;
    v2.z *= z;
    v3.x *= x;
    v3.y *= y;
    v3.z *= z;
}


void  ContourTriData::execRotate(Quaternion<double> q)
{
    v1 = q.execRotation(v1);
    v2 = q.execRotation(v2);
    v3 = q.execRotation(v3);
    n1 = q.execRotation(n1);
    n2 = q.execRotation(n2);
    n3 = q.execRotation(n3);
}



///////////////////////////////////////////////////////////////////////////////////////////////////
// Contour Base Data
//

void  ContourBaseData::init(int idx, int num)
{
    num_index  = idx;
    num_data   = num;
    vcount     = 3;

    index      = NULL;
    vertex     = NULL;
    normal     = NULL;
    texcrd     = NULL;
    weight     = NULL;
}


// ContourBaseData の配列をまとめて確保する．Vector は従来のゼロ埋めと同じ値 (信頼度 c=0) にする．
static bool  _alloc_contour_arrays(int num_index, int num_data, int*& index, Vector<double>*& vertex,
                                   Vector<double>*& normal, UVMap<double>*& texcrd, ArrayParam<int>*& weight)
{
    index  = NULL;
    vertex = normal = NULL;
    texcrd = NULL;
    weight = NULL;
    if (num_index<0 || num_data<0 || (size_t)num_index>SIZE_MAX/sizeof(int)) return false;

    // 0個でも NULL にならないように 1以上を確保する
    int isz = Max(num_index, 1);
    int dsz = Max(num_data,  1);
    index  = (int*)malloc(sizeof(int)*(size_t)isz);
    vertex = newArray<Vector<double> >(dsz);
    normal = newArray<Vector<double> >(dsz);
    texcrd = newArray<UVMap<double> >(dsz);
    weight = newArray<ArrayParam<int> >(dsz);       // 各要素は空 (size 0, NULL)

    if (index==NULL || vertex==NULL || normal==NULL || texcrd==NULL || weight==NULL) {
        freeNull(index);
        deleteArrayNull(vertex);
        deleteArrayNull(normal);
        deleteArrayNull(texcrd);
        deleteArrayNull(weight);
        return false;
    }

    memset(index, 0, sizeof(int)*(size_t)isz);
    for (int i=0; i<dsz; i++) {
        vertex[i].init(0.0);
        normal[i].init(0.0);
    }
    return true;
}


// _alloc_contour_arrays() で確保した配列を解放する．
static void  _free_contour_arrays(int*& index, Vector<double>*& vertex, Vector<double>*& normal,
                                  UVMap<double>*& texcrd, ArrayParam<int>*& weight, int num_data)
{
    freeNull(index);
    deleteArrayNull(vertex);
    deleteArrayNull(normal);
    deleteArrayNull(texcrd);
    freeArrayParams<int>(weight, num_data);
    weight = NULL;
}


void  ContourBaseData::free(void)
{
    _free_contour_arrays(index, vertex, normal, texcrd, weight, num_data);
    init(0, 0);
}


/**
bool  ContourBaseData::getm(void)

num_index, num_data 分の領域を確保する．index は 0，vertex, normal は 0ベクトル (信頼度 0)，texcrd は 0，weight は空になる．@n
既に持っている領域は解放しない (浅いコピーで共有している場合があるため)．必要なら先に free() を呼ぶこと．@n
確保した配列は free() で解放する．vertex, normal, texcrd, weight は new[] で確保されるので，個別に解放する場合は delete[] を使う．

@retval true  成功．
@retval false 失敗．全てのポインタは NULL になる．
*/
bool  ContourBaseData::getm(void)
{
    if (!_alloc_contour_arrays(num_index, num_data, index, vertex, normal, texcrd, weight)) {
        init(0, 0);
        return false;
    }
    return true;
}


/**
bool  ContourBaseData::dup(const ContourBaseData& a)

a の複製を新しい領域に作る．自分自身の複製は何もしない．@n
既に持っている領域は解放しない (浅いコピーで他から参照されている場合があり，単独で所有しているかを確認できないため)．
このオブジェクトが単独で所有している場合は，先に free() を呼ぶこと．

@param  a  複製元
@retval true  成功 (自分自身の場合も含む)．
@retval false 失敗．このオブジェクトは変更しない．
*/
bool  ContourBaseData::dup(const ContourBaseData& a)
{
    if (this==&a) return true;

    int*             nidx = NULL;
    Vector<double>*  nvtx = NULL;
    Vector<double>*  nnrm = NULL;
    UVMap<double>*   nmap = NULL;
    ArrayParam<int>* nwgt = NULL;
    if (!_alloc_contour_arrays(a.num_index, a.num_data, nidx, nvtx, nnrm, nmap, nwgt)) return false;

    bool ok = true;
    if (a.index!=NULL) for (int i=0; i<a.num_index; i++) nidx[i] = a.index[i];
    for (int i=0; i<a.num_data && ok; i++) {
        if (a.vertex!=NULL) nvtx[i] = a.vertex[i];
        if (a.normal!=NULL) nnrm[i] = a.normal[i];
        if (a.texcrd!=NULL) nmap[i] = a.texcrd[i];
        if (a.weight!=NULL) ok = nwgt[i].dup(a.weight[i], false);
    }
    if (!ok) {
        _free_contour_arrays(nidx, nvtx, nnrm, nmap, nwgt, a.num_data);
        return false;
    }

    // 古い領域は解放しない (所有を確認できないため．init()/getm() と同じ)
    num_index = a.num_index;
    num_data  = a.num_data;
    vcount    = a.vcount;
    index  = nidx;
    vertex = nvtx;
    normal = nnrm;
    texcrd = nmap;
    weight = nwgt;
    return true;
}


void  ContourBaseData::execScale(Vector<double> scale)
{
    for (int i=0; i<num_data;  i++) {
        vertex[i].x *= scale.x;
        vertex[i].y *= scale.y;
        vertex[i].z *= scale.z;
    }
}


void  ContourBaseData::execShift(Vector<double> shift)
{
    for (int i=0; i<num_data; i++) {
        vertex[i].x += shift.x;
        vertex[i].y += shift.y;
        vertex[i].z += shift.z;
    }
}


void  ContourBaseData::execRotate(Quaternion<double> quat)
{
    for (int i=0; i<num_data; i++) {
        vertex[i] = VectorRotation(vertex[i], quat);
        normal[i] = VectorRotation(normal[i], quat);
    }
}



///////////////////////////////////////////////////////////////////////////////////////////////////
// Triangle Polygon Data
//

void  TriPolygonData::init(void)
{
    polygonNum = -1;
    has_normal = false;
    has_texcrd = false;
    has_weight = false;
    //
    for (int i=0; i<3; i++) {
        vertex[i].init();
        normal[i].init();
        texcrd[i].init();
        weight[i].init();
    }
}


void  TriPolygonData::free(void)
{
    for (int i=0; i<3; i++) {
        weight[i].free();
    }
    init();
}


/**
bool  TriPolygonData::dup(const TriPolygonData& a)

a の複製を作る．weight は新しい領域にコピーする．自分自身の複製は何もしない．@n
既に持っている weight の領域は解放しない (浅いコピーで他から参照されている場合があり，単独で所有しているかを確認できないため)．
このオブジェクトが単独で所有している場合は，先に free() を呼ぶこと．@n
以前の版は古い weight を常に解放していた．

@param  a  複製元
@retval true  成功 (自分自身の場合も含む)．
@retval false weight のメモリを確保できなかった．このオブジェクトは変更しない．
*/
bool  TriPolygonData::dup(const TriPolygonData& a)
{
    if (this==&a) return true;

    ArrayParam<int> nwgt[3];
    for (int i=0; i<3; i++) {
        if (!nwgt[i].dup(a.weight[i], false)) {
            for (int j=0; j<i; j++) nwgt[j].free();
            return false;
        }
    }

    polygonNum = a.polygonNum;     ///< ポリゴン番号
    has_normal = a.has_normal;     ///< 配列データの場合，一番最初のデータが値を持っていれば十分である．
    has_texcrd = a.has_texcrd;     ///< 配列データの場合，一番最初のデータが値を持っていれば十分である．
    has_weight = a.has_weight;     ///< 配列データの場合，一番最初のデータが値を持っていれば十分である．
    //
    for (int i=0; i<3; i++) {
        vertex[i] = a.vertex[i];
        normal[i] = a.normal[i];
        texcrd[i] = a.texcrd[i];
        weight[i] = nwgt[i];            // 新しい領域をそのまま持つ (nwgt はデストラクタで解放しない)．古い領域は解放しない
    }
    return true;
}


void  TriPolygonData::execScale(Vector<double> scale)
{
    for (int i=0; i<3; i++) {
        vertex[i].x *= scale.x;
        vertex[i].y *= scale.y;
        vertex[i].z *= scale.z;
    }
}


void  TriPolygonData::execShift(Vector<double> shift)
{
    for (int i=0; i<3; i++) {
        vertex[i].x += shift.x;
        vertex[i].y += shift.y;
        vertex[i].z += shift.z;
    }
}


void  TriPolygonData::execRotate(Quaternion<double> quat)
{
    for (int i=0; i<3; i++) {
        vertex[i] = VectorRotation(vertex[i], quat);
        normal[i] = VectorRotation(normal[i], quat);
    }
}



//////////////////////////////////////////////////////////////////////////////////
//

/**
TriPolygonData*  jbxl::dupTriPolygonData(TriPolygonData* data, int num)

TriPolygonData の配列 (num個) を複製する．戻り値の配列は new[] で確保されるので，freeTriPolygonData(p, num) で解放する．

@param  data  複製元の配列
@param  num   配列の要素数
@return 複製した配列
@retval NULL 失敗．
*/
TriPolygonData* jbxl::dupTriPolygonData(TriPolygonData* data, int num)
{
    if (data==NULL || num<=0) return NULL;

    TriPolygonData* dup = newArray<TriPolygonData>(num);
    if (dup==NULL) return NULL;

    for (int i=0; i<num; i++) {
        if (!dup[i].dup(data[i])) {     // weight も複製される
            delete[] dup;               // デストラクタが各要素の weight を解放する
            return NULL;
        }
    }
    return dup;
}


/**
TriPolygonData*  jbxl::joinTriPolygonData(TriPolygonData*& first, int num_p, TriPolygonData*& next, int num_n)

二つの TriPolygonData の配列を結合した新しい配列を返す．成功した場合，first と next は解放されて NULL になる．@n
どちらかが NULL の場合はもう一方をそのまま返す．配列は new[] で確保されたものでなければならない．

@param[in,out] first  前に置く配列
@param         num_p  first の要素数
@param[in,out] next   後に置く配列
@param         num_n  next の要素数
@return 結合した配列
@retval NULL 失敗．first と next は変更しない．
*/
TriPolygonData*  jbxl::joinTriPolygonData(TriPolygonData*& first, int num_p, TriPolygonData*& next, int num_n)
{
    if (first==NULL) return next;
    if (next ==NULL) return first;
    if (num_p<0 || num_n<0 || num_p>INT_MAX-num_n || num_p+num_n<=0) return NULL;

    TriPolygonData* join = newArray<TriPolygonData>(num_p+num_n);
    if (join==NULL) return NULL;

    int num = 0;
    for (int i=0; i<num_p; i++) {
        if (!join[i].dup(first[i])) {
            delete[] join;
            return NULL;
        }
        if (join[i].polygonNum>num) num = join[i].polygonNum;
    }
    num += 1;

    for (int i=0; i<num_n; i++) {
        if (!join[num_p+i].dup(next[i])) {
            delete[] join;
            return NULL;
        }
        join[num_p+i].polygonNum += num;
    }

    freeTriPolygonData(first, num_p);
    freeTriPolygonData(next,  num_n);

    return join;
}


/**
void  jbxl::freeTriPolygonData(TriPolygonData*& tridata, int n)

new[] で確保した TriPolygonData の配列を解放する．各要素の weight はデストラクタ (free()) で解放される．

@param[in,out] tridata  解放する配列．解放後は NULL になる
@param         n        配列の要素数．0以下の場合は何もしない
*/
void  jbxl::freeTriPolygonData(TriPolygonData*& tridata, int n)
{
    //DEBUG_MODE PRINT_MESG("JBXL::freeTriPolygonData(): start.\n");
    if (n<=0) return;

    deleteArrayNull(tridata);
    //DEBUG_MODE PRINT_MESG("JBXL::freeTriPolygonData(): end.\n");
}



///////////////////////////////////////////////////////////////////////////////////////////////////
// SkinJointData
//

void  SkinJointData::init(int n)
{
    num_joints = 0;
    pelvis_offset = 0.0;

    inverse_bind = NULL;
    alt_inverse_bind = NULL;
    // AffineTrans::init() は既存の行列を解放しないので，reset() でコンストラクタ（または前回の init()）が確保した行列を
    // 解放してから単位変換にする．bind_shape は SkinJointData が所有し，他と共有しない．
    bind_shape.reset();
    joint_names.init();

    if (n>0) {
        // AffineTrans のコンストラクタが単位変換 (4x4 の行列) を作る
        inverse_bind     = newArray<AffineTrans<double> >(n);
        alt_inverse_bind = newArray<AffineTrans<double> >(n);
        if (inverse_bind==NULL || alt_inverse_bind==NULL) {   // 確保に失敗したら Joint無しにする
            if (inverse_bind!=NULL)     for (int i=0; i<n; i++) inverse_bind[i].free();
            if (alt_inverse_bind!=NULL) for (int i=0; i<n; i++) alt_inverse_bind[i].free();
            deleteArrayNull(inverse_bind);
            deleteArrayNull(alt_inverse_bind);
            return;
        }
        num_joints = n;
        joint_names.init(num_joints);
    }
}


void  SkinJointData::free()
{
    // AffineTrans のデストラクタは行列を解放しないので，先に free() する
    if (inverse_bind!=NULL)     for (int i=0; i<num_joints; i++) inverse_bind[i].free();
    if (alt_inverse_bind!=NULL) for (int i=0; i<num_joints; i++) alt_inverse_bind[i].free();
    deleteArrayNull(inverse_bind);
    deleteArrayNull(alt_inverse_bind);
    bind_shape.free();
    //
    joint_names.free_ptr();
    joint_names.free();

    // init() を呼ぶと bind_shape の行列を確保し直し，デストラクタはそれを解放しないので，確保せずに初期値に戻す．
    // free() の後の bind_shape は行列を持たない．再利用する場合は init(n) を呼ぶこと．
    num_joints    = 0;
    pelvis_offset = 0.0;
}

