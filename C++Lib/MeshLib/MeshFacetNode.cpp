/**
@brief    メッシュの 1つの面のポリゴンデータを保持する MeshFacetNode の実装と，法線・スキンの重みの補完
@file     MeshFacetNode.cpp
@author   Fumi.Iseki (C)

頂点データの重複の整理，UV 座標の変換と生成，長さ 0 の法線の補完，重みの無い頂点への近くの重みの複写を行う．
*/

#include  "MeshFacetNode.h"
#include  <vector>
#include  <new>
#include  <cfloat>
#include  <cmath>
#include  <algorithm>


using namespace jbxl;


///////////////////////////////////////////////////////////////////////////////////////////////////
// MeshFacetNode クラス
//

void  MeshFacetNode::init(void)
{
    same_material= false;
    material_id  = init_Buffer();
    facet_no     = -1;
    material_param.init();

    num_vertex   = 0;
    num_texcrd   = 0;
    num_polygon  = 0;
    num_index    = 0;

    data_index   = NULL;
    vertex_value = NULL;
    normal_value = NULL;
    texcrd_value = NULL;
    weight_value = NULL;

    next         = NULL;
    prev         = NULL;
}


/**
@brief ノードにマテリアルパラメータを設定し，他のノードに同じマテリアルが存在するかチャックする．

@param  mparam  設定するマテリアルのパラメータ．複製して設定する
*/
void  MeshFacetNode::setMaterialParam(MaterialParam mparam)
{
    material_param.free();
    material_param.dup(mparam);
    material_param.enable = true;

    MeshFacetNode* node = prev;
    while (node!=NULL) {
        if (isSameMaterial(material_param, node->material_param)) {
            setMaterialID(_tochar(node->material_id.buf));
            same_material = true;
            return;
        }
        node = node->prev;
    }

    node = next;
    while (node!=NULL) {
        if (isSameMaterial(material_param, node->material_param)) {
            setMaterialID(_tochar(node->material_id.buf));
            same_material = true;
            return;
        }
        node = node->next;
    }
    return;
}


void  MeshFacetNode::setMaterialID(const char* str)
{
    free_Buffer(&material_id);
    
    if (str!=NULL) {
        if (!strncmp(str, JBXL_MATERIAL_PREFIX, strlen(JBXL_MATERIAL_PREFIX))) {
            material_id = make_Buffer_str(str);
        }
        else {
            char* texture_name = material_param.getName();
            if (texture_name==NULL) return;

            material_id = make_Buffer_str(JBXL_MATERIAL_PREFIX);
            Buffer texture_id = make_Buffer_bystr(texture_name);
            del_file_extension_Buffer(&texture_id);
            cat_Buffer(&texture_id, &material_id);
            free_Buffer(&texture_id);
            //
            cat_s2Buffer("_", &material_id);
            cat_s2Buffer(str, &material_id);
        }
    }
    //
    else {
        char* texture_name = material_param.getName();
        if (texture_name==NULL) return;

        material_id = make_Buffer_str(JBXL_MATERIAL_PREFIX);
        Buffer texture_id = make_Buffer_bystr(texture_name);
        del_file_extension_Buffer(&texture_id);
        cat_Buffer(&texture_id, &material_id);
        free_Buffer(&texture_id);
    }

    canonical_filename_Buffer(&material_id, TRUE);
    return;
}


void  MeshFacetNode::set(int vertex, int polygon, int vcount)
{
    num_vertex  = vertex;
    num_texcrd  = num_vertex;
    num_polygon = polygon;
    num_index   = num_polygon*vcount;

    return;
}


/**
next 以降は freeMeshFacetList() で解放する．
*/
void  MeshFacetNode::free(void)
{
    delMaterialParam();
    free_Buffer(&material_id);
    free_value();
}


void  MeshFacetNode::free_value(void)
{
    freeNull(data_index); 
    deleteArrayNull(vertex_value);      // new[] で確保している
    deleteArrayNull(normal_value); 
    deleteArrayNull(texcrd_value); 
    freeArrayParams<int>(weight_value, num_vertex); 

    data_index   = NULL;
    vertex_value = NULL;
    normal_value = NULL;
    texcrd_value = NULL; 
    weight_value = NULL; 
}


void  MeshFacetNode::clear(void)
{
    this->free();
    init();
}


/**
bool  MeshFacetNode::getm(int vertex, int polygon, int vcount)

必要なメモリを確保する．
失敗，成功に係らず，以前のメモリは開放される (MeshFacetNode はデストラクタで解放するので，領域を所有している)．@n
data_index は malloc，vertex_value, normal_value, texcrd_value, weight_value は new[] で確保する．
vertex_value, normal_value は 0ベクトル (従来のゼロ埋めと同じく信頼度 0)，weight_value の各要素は空になる．

@retval true  メモリの確保に成功．
@retval false メモリの確保に失敗．

@param vertex   頂点の数
@param polygon  ポリゴンの数
@param vcount   １ポリゴン当たりの頂点数（固定）
*/
bool  MeshFacetNode::getm(int vertex, int polygon, int vcount)
{
    free_value();

    if (vertex >0) num_vertex  = vertex;
    if (polygon>0) num_polygon = polygon;
    if (vcount >0) num_index   = num_polygon*vcount;

    if (num_vertex<=0 || num_polygon<=0 || num_index<=0) return false;
    if ((size_t)num_index>SIZE_MAX/sizeof(int) || (size_t)num_vertex>SIZE_MAX/sizeof(Vector<double>) ||
        (size_t)num_vertex>SIZE_MAX/sizeof(ArrayParam<int>)) return false;
    num_texcrd = num_vertex;

    data_index   = (int*)malloc(sizeof(int)*num_index);
    vertex_value = newArray<Vector<double> >(num_vertex);
    normal_value = newArray<Vector<double> >(num_vertex);
    texcrd_value = newArray<UVMap<double> >(num_texcrd);
    weight_value = newArray<ArrayParam<int> >(num_vertex);      // option．各要素は空 (size 0)

    if (data_index==NULL || vertex_value==NULL || normal_value==NULL || texcrd_value==NULL || weight_value==NULL) {
        freeNull(data_index);
        deleteArrayNull(vertex_value);
        deleteArrayNull(normal_value);
        deleteArrayNull(texcrd_value);
        deleteArrayNull(weight_value);  // まだ中身は無いので，そのまま解放する
        return false;
    }

    memset(data_index, 0, sizeof(int)*num_index);
    for (int i=0; i<num_vertex; i++) {
        vertex_value[i].init(0.0);      // 従来のゼロ埋めと同じ値 (コンストラクタの既定は信頼度 1.0)
        normal_value[i].init(0.0);
    }

    return true;
}


/**
bool  MeshFacetNode::computeVertexDirect(ContourBaseData* facetdata)

インデックス化された頂点データを直接 MeshObjectのデータとしてインポートする．

@param  facetdata ContourBaseDataへのポインタ．
@return インポートに成功したかどうか．
*/
bool  MeshFacetNode::computeVertexDirect(ContourBaseData* facetdata)
{
    if (facetdata==NULL) return false;
    if (facetdata->index==NULL || facetdata->vertex==NULL || facetdata->normal==NULL) return false;
    if (facetdata->vcount<=0) return false;

    // num_data -> num_vertex, num_index/vcount -> num_polygon, num_index -> num_index
    free_value();       // 古い weight は古い頂点数で解放する
    set(facetdata->num_data, facetdata->num_index/facetdata->vcount, facetdata->vcount);
    if (!getm()) return false;

    // num_index は vcount の倍数に切り捨てられている
    for (int i=0; i<num_index; i++) {
        data_index[i]   = facetdata->index[i];
    }
    for (int i=0; i<num_vertex; i++) {
        vertex_value[i] = facetdata->vertex[i];
        normal_value[i] = facetdata->normal[i];
        if (facetdata->weight!=NULL && !weight_value[i].dup(facetdata->weight[i], false)) {
            free_value();       // 重みの確保に失敗
            return false;
        }
    }
    if (facetdata->texcrd!=NULL) {
        for (int i=0; i<num_texcrd; i++) {
            texcrd_value[i] = facetdata->texcrd[i];
        }
    }

    return true;
}


/**
bool  MeshFacetNode::computeVertexByBREP(ContourBaseData* facetdata)

BREPを使用して，頂点データを処理する．頂点データは再インデックス化される@n
データがインデックス化されていない場合，重複頂点を削除するのでデータサイズが小さくなる．@n
法線ベクトルが計算されていない場合（facetdata->normal がNULLの場合），法線ベクトルを計算する．@n
頂点数が多い場合は，処理に時間が掛かる．@n

@param  facetdata ContourBaseDataへのポインタ．
@return インポートに成功したかどうか．
*/
bool  MeshFacetNode::computeVertexByBREP(ContourBaseData* facetdata)
{
    if (facetdata==NULL) return false;
    if (facetdata->index==NULL || facetdata->vertex==NULL || facetdata->normal==NULL) return false;

    BREP_SOLID* brep = new BREP_SOLID();
    if (brep==NULL) return false;
    // 重複登録を許可しない．データチェックはしない．
    CreateTriSolidFromVector(brep, facetdata->num_data, facetdata->vertex, facetdata->normal, facetdata->texcrd, facetdata->weight, false, false); 

    long int  vnum;
    BREP_VERTEX** vertex_data = GetOctreeVertices(brep->octree, &vnum);
    if (vertex_data==NULL) {
        freeBrepSolid(brep);
        return false;
    }
    int vcount = facetdata->vcount;

    // メモリの確保
    free_value();
    set((int)vnum, brep->facetno, vcount);
    if (!getm()) {
        ::free(vertex_data);
        freeBrepSolid(brep);
        return false;
    }

    // Vertex & Normal & Texcoord
    for (int i=0; i<num_vertex; i++) {
        vertex_value[i] = vertex_data[i]->point;
        normal_value[i] = vertex_data[i]->normal;
        texcrd_value[i] = vertex_data[i]->uvmap;
        if (!weight_value[i].dup(vertex_data[i]->weight, false)) {     // 重みの確保に失敗
            free_value();
            ::free(vertex_data);
            freeBrepSolid(brep);
            return false;
        }
    }

    // Index
    int polyn = 0;
    BREP_CONTOUR_LIST::iterator icon;
    for (icon=brep->contours.begin(); icon!=brep->contours.end() && polyn<num_polygon; icon++){
        BREP_WING* wing = (*icon)->wing;
        for (int i=0; i<vcount && wing!=NULL; i++) {
            BREP_VERTEX* vertex = wing->vertex;
            if (vertex!=NULL && vertex->index>=0 && vertex->index<num_vertex) {
                data_index[polyn*vcount+i] = vertex->index;
            }
            wing = wing->next;
        }
        polyn++;
    }

    ::free(vertex_data);
    freeBrepSolid(brep);

    return true;
}


/**
bool  MeshFacetNode::computeVertexDirect(Vector<double>* impvtx, Vector<double>* impnrm, UVMap<double>* impmap, ArrayParam<int>* impwgt, int impnum, int vcount)

整列化（インデックス化ではない）された頂点データを直接 MeshObjectのデータとしてインポートする．@n
元のデータの再現性が良い．処理時間が早い．@n
法線ベクトルが必須．データサイズは大きくなる．@n

@param impvtx インポートする頂点の座標データ（必須）
@param impnrm インポートする法線ベクトルデータ（必須）
@param impmap インポートする頂点のUVマップデータ（オプション）
@param impwgt インポートする頂点の重みデータ（オプション）
@param impnum インポートするデータの数
@param vcount ポリゴンの頂点数．通常は 3
@return インポートに成功したかどうか．
*/
bool  MeshFacetNode::computeVertexDirect(Vector<double>* impvtx, Vector<double>* impnrm, UVMap<double>* impmap, ArrayParam<int>* impwgt, int impnum, int vcount)
{
    if (impvtx==NULL || impnrm==NULL || vcount<=0) return false;

    free_value();
    set(impnum, impnum/vcount, vcount);
    if (!getm()) return false;

    for (int i=0; i<num_vertex; i++) {
        vertex_value[i] = impvtx[i];
        normal_value[i] = impnrm[i];
    }
    for (int i=0; i<num_index; i++) {     // num_index は vcount の倍数に切り捨てられている
        data_index[i]   = i;
    }
    if (impmap!=NULL) {
        for (int i=0; i<num_vertex; i++) {
            texcrd_value[i] = impmap[i];
        }
    }
    if (impwgt!=NULL) {
        for (int i=0; i<num_vertex; i++) {
            if (!weight_value[i].dup(impwgt[i], false)) {      // 重みの確保に失敗
                free_value();
                return false;
            }
        }
    }

    return true;
}


/**
bool  MeshFacetNode::computeVertexByBREP(Vector<double>* impvtx, Vector<double>* impnrm, UVMap<double>* impmap, ArrayParam<int>* impwgt, int impnum, int vcount)

BREPを使用して，頂点データを処理する．頂点データは再インデックス化される@n
データがインデックス化されていない場合，重複頂点を削除するのでデータサイズが小さくなる．@n
法線ベクトルが計算されていない場合（impnrmがNULLの場合），法線ベクトルを計算する．@n
頂点数が多い場合は，処理に時間が掛かる．@n

@param impvtx インポートする頂点の座標データ．（必須）
@param impnrm インポートする法線ベクトルデータ．NULLの場合，再計算が行われる．（オプション）
@param impmap インポートする頂点のUVマップデータ．（オプション）
@param impwgt インポートする頂点の重みデータ．（オプション）
@param impnum インポートするデータの数
@param vcount ポリゴンの頂点数．通常は 3
@return インポートに成功したかどうか．
*/
bool  MeshFacetNode::computeVertexByBREP(Vector<double>* impvtx, Vector<double>* impnrm, UVMap<double>* impmap, ArrayParam<int>* impwgt, int impnum, int vcount)
{
    if (impvtx==NULL) return false;

    BREP_SOLID* brep = new BREP_SOLID();
    if (brep==NULL) return false;
    CreateTriSolidFromVector(brep, impnum, impvtx, impnrm, impmap, impwgt, false, false);   // 重複登録を許可しない．データチェックはしない．

    long int  vnum;
    BREP_VERTEX** vertex_data = GetOctreeVertices(brep->octree, &vnum);
    if (vertex_data==NULL) {
        freeBrepSolid(brep);
        return false;
    }

    // メモリの確保
    free_value();
    set((int)vnum, brep->facetno, vcount);
    if (!getm()) {
        ::free(vertex_data);
        freeBrepSolid(brep);
        return false;
    }

    // Vertex & Normal & Texcoord
    for (int i=0; i<num_vertex; i++) {
        vertex_value[i] = vertex_data[i]->point;
        normal_value[i] = vertex_data[i]->normal;
        texcrd_value[i] = vertex_data[i]->uvmap;
        if (!weight_value[i].dup(vertex_data[i]->weight, false)) {     // 重みの確保に失敗
            free_value();
            ::free(vertex_data);
            freeBrepSolid(brep);
            return false;
        }
    }

    // Index
    int polyn = 0;
    BREP_CONTOUR_LIST::iterator icon;
    for (icon=brep->contours.begin(); icon!=brep->contours.end() && polyn<num_polygon; icon++){
        BREP_WING* wing = (*icon)->wing;
        for (int i=0; i<vcount && wing!=NULL; i++) {
            BREP_VERTEX* vertex = wing->vertex;
            if (vertex!=NULL && vertex->index>=0 && vertex->index<num_vertex) {
                data_index[polyn*vcount+i] = vertex->index;
            }
            wing = wing->next;
        }
        polyn++;
    }

    ::free(vertex_data);
    freeBrepSolid(brep);

    return true;
}


void  MeshFacetNode::execAffineTransUVMap(UVMap<double>* uvmap, int uvnum)
{
    if (uvmap==NULL) uvmap = texcrd_value;
    if (uvnum==-1)   uvnum = num_texcrd;

    material_param.texture.execTrans(uvmap, uvnum);

    return;
}


/**
UVMap<double>*  MeshFacetNode::generatePlanarUVMap(Vector<double> scale, UVMap<double>* uvmap)

頂点データから，各 nodeの Planar UVマップを生成する@n
頂点データ(vertex_value, normal_value) がインポート済みでなければならない．@n

@param  scale オブジェクトのサイズ
@param  uvmap 生成したオブジェクトを格納する UVMapへのポインタ(サイズは num_texcrd). NULLの場合は領域を new[] で新たに確保する (delete[] で解放すること)．
@return UVMap へのポインタ．サイズは num_texcrd. 失敗した場合は NULL

@sa libopenmetaverse OpenMetaverse.Rendering.Meshmerizer:MeshmerizerR.cs
*/
UVMap<double>*  MeshFacetNode::generatePlanarUVMap(Vector<double> scale, UVMap<double>* uvmap)
{
    if (num_texcrd!=num_vertex) return NULL;

    if (uvmap==NULL) {
        uvmap = newArray<UVMap<double> >(num_texcrd);      // 各要素は (0, 0)
        if (uvmap==NULL) return NULL;
    }

    for (int i=0; i<num_texcrd; i++) {
        //
        Vector<double> binormal;

        if (normal_value[i].x>=0.5 || normal_value[i].x<=-0.5) {
            binormal.set(0.0, 1.0, 0.0);
            if (normal_value[i].x<0.0) binormal = - binormal;
        }
        else {
            binormal.set(1.0, 0.0, 0.0);
            if (normal_value[i].y>0.0) binormal = - binormal;
        }

        Vector<double> tangent = binormal^normal_value[i];
        Vector<double> pos(vertex_value[i].x*scale.x, vertex_value[i].y*scale.y, vertex_value[i].z*scale.z);

        uvmap[i].u = 0.5 + (binormal*pos)*2.0;
        uvmap[i].v = 0.5 - (tangent *pos)*2.0;
    }

    return uvmap;
}



///////////////////////////////////////////////////////////////////

void  jbxl::freeMeshFacetList(MeshFacetNode*& node)
{
    if (node==NULL) return;

    MeshFacetNode* next = node->next;
    if (next!=NULL) freeMeshFacetList(next);

    freeMeshFacetNode(node);

    return;
}


//
/**
node をリストから外して解放する．

@param  node  削除するノード
@return 次のノード．無い場合は NULL
*/
MeshFacetNode*  jbxl::DelMeshFacetNode(MeshFacetNode* node)
{
    if (node==NULL) return NULL;

    if (node->prev!=NULL) node->prev->next = node->next;
    if (node->next!=NULL) node->next->prev = node->prev;
            
    MeshFacetNode* next = node->next;
    freeMeshFacetNode(node);

    return next;
}


// in MeshFacetNode.h
// inline void  freeMeshFacetNode(MeshFacetNode*& node) { if(node!=NULL) { node->free(); delete node; node=NULL;} }


/**
node をリストの list の直後に追加する．

@param  list  追加する位置のノード．NULL の場合は node を返す
@param  node  追加するノード．NULL の場合は list を返す
@return 追加したノード
*/
MeshFacetNode*  jbxl::AddMeshFacetNode(MeshFacetNode* list, MeshFacetNode* node)
{
    if (list==NULL) return node;
    if (node==NULL) return list;

    node->prev = list;
    node->next = list->next;

    if (list->next!=NULL) list->next->prev = node;
    list->next = node;

    return node;
}


/// 法線が零ベクトルか (FillZeroNormals())
static inline bool  _zero_normal(const Vector<double>& n)
{
    return n.x==0.0 && n.y==0.0 && n.z==0.0;
}


/// 頂点の座標が全て有限か (FillZeroNormals())
static inline bool  _finite_vertex(const Vector<double>& v)
{
    return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
}


/**
辺 b - a の単位方向ベクトルを u に求める (FillZeroNormals())．a, b は有限の座標．
<ul>
<li>差がオーバーフローする場合（正負の極大座標）は，両方を 1/2 にしてから差を取る．</li>
<li>差を最大の成分が [0.5, 1) になるように 2 のべき乗で縮尺してから長さを計算する（極小・極大の辺でも 2乗が
  アンダーフロー・オーバーフローしない．縮尺は辺ごとに独立に行うので，辺の長さが極端に違っても短い辺は消えない）．</li>
</ul>

@return 長さが 0 の辺は false
*/
static bool  _edge_direction(const Vector<double>& a, const Vector<double>& b, double u[3])
{
    double d[3] = {b.x - a.x, b.y - a.y, b.z - a.z};
    if (!std::isfinite(d[0]) || !std::isfinite(d[1]) || !std::isfinite(d[2])) {
        // 1/2 倍は非正規化数でなければ正確．オーバーフローする成分の大きさに比べて，非正規化数の丸めは無視できる．
        d[0] = b.x*0.5 - a.x*0.5;
        d[1] = b.y*0.5 - a.y*0.5;
        d[2] = b.z*0.5 - a.z*0.5;
    }
    double mx = (std::max)((std::max)(fabs(d[0]), fabs(d[1])), fabs(d[2]));
    if (!std::isfinite(mx) || mx<=0.0) return false;
    int ex = 0;
    frexp(mx, &ex);
    for (int k=0; k<3; k++) d[k] = ldexp(d[k], -ex);
    double ln = sqrt(d[0]*d[0] + d[1]*d[1] + d[2]*d[2]);    // [0.5, sqrt(3))
    for (int k=0; k<3; k++) u[k] = d[k]/ln;
    return true;
}


/**
int  jbxl::FillZeroNormals(const Vector<double>* vertex, Vector<double>* normal, int num_vertex, const int* index, int num_index)

零ベクトルの法線を補う．OBJData, FBXData の出力の処理と同じ規則を，変換前の座標で行う．
<ul>
<li>零ベクトルの法線の頂点は，その頂点を含む（index の順で）最初の退化していない三角形の面の法線（単位ベクトル）にする．</li>
<li>そのような三角形が無い頂点（面積 0 の三角形だけに使われる頂点等）は (0,0,1) にする．</li>
<li>補った法線の n（ノルムのキャッシュ）は 1.0 にする．c, d は変更しない．</li>
<li>零でない法線（長さが 1 でないもの，有限でないものを含む）は n, c, d も含めて変更しない（有限でない値の検査は呼出し側で行う）．</li>
</ul>

三角形の扱い
<ul>
<li>index は 3頂点の三角形の並び．num_index が 3 の倍数でない場合，末尾の余り（1 又は 2個）は使わない．</li>
<li>範囲外（負又は num_vertex 以上）の index を含む三角形，有限でない座標の頂点を含む三角形は使わない（エラーにはしない）．</li>
<li>退化の判定は OBJData, FBXData と同じく |e1 x e2| <= Zero_Eps*|e1|*|e2|．ただし，辺 e1, e2 をそれぞれ単位ベクトルにしてから
  |u1 x u2| <= Zero_Eps で判定する（数学的に同じ．辺の長さの桁が極端に違う場合や極大・極小の座標でも，
  オーバーフロー・アンダーフローで判定が変わらない）．面の法線は u1 x u2 を正規化したもの（e1 x e2 と同じ向き）．</li>
</ul>

@param  vertex      頂点の座標．要素数は num_vertex．index が NULL の場合は使わない（NULL でもよい）．
@param  normal      法線．要素数は num_vertex．零ベクトルの要素が変更される．
@param  num_vertex  頂点数（0 以上）
@param  index       三角形のインデックス．要素数は num_index．NULL の場合は全て (0,0,1) で補う．
@param  num_index   index の要素数（0 以上）
@return 補った頂点の数．引数が不正な場合（normal が NULL，num_vertex が負，index が NULL でないのに vertex が NULL
        又は num_index が負）は JBXL_ARGS_ERROR（何も変更しない）
*/
int  jbxl::FillZeroNormals(const Vector<double>* vertex, Vector<double>* normal, int num_vertex, const int* index, int num_index)
{
    if (normal==NULL || num_vertex<0) return JBXL_ARGS_ERROR;
    if (index!=NULL && (vertex==NULL || num_index<0)) return JBXL_ARGS_ERROR;

    int num = 0;
    for (int i=0; i<num_vertex; i++) {
        if (_zero_normal(normal[i])) num++;
    }
    if (num==0) return 0;

    // 補った法線は単位ベクトルなので，零ベクトルのままの頂点だけが未処理（作業領域は使わない）
    if (index!=NULL) {
        size_t nidx = (size_t)num_index;    // 非負を検査済み．i+2 は size_t でオーバーフローしない
        for (size_t i=0; i+2<nidx; i+=3) {
            int v[3] = {index[i], index[i+1], index[i+2]};
            if (v[0]<0 || v[1]<0 || v[2]<0 || v[0]>=num_vertex || v[1]>=num_vertex || v[2]>=num_vertex) continue;
            if (!_zero_normal(normal[v[0]]) && !_zero_normal(normal[v[1]]) && !_zero_normal(normal[v[2]])) continue;
            if (!_finite_vertex(vertex[v[0]]) || !_finite_vertex(vertex[v[1]]) || !_finite_vertex(vertex[v[2]])) continue;
            double u1[3], u2[3];
            if (!_edge_direction(vertex[v[0]], vertex[v[1]], u1)) continue;     // 長さ 0 の辺
            if (!_edge_direction(vertex[v[0]], vertex[v[2]], u2)) continue;
            double fn[3] = {u1[1]*u2[2] - u1[2]*u2[1], u1[2]*u2[0] - u1[0]*u2[2], u1[0]*u2[1] - u1[1]*u2[0]};
            double ln = sqrt(fn[0]*fn[0] + fn[1]*fn[1] + fn[2]*fn[2]);       // <= 1 (有限)
            if (!(ln>Zero_Eps) || ln<=0.0) continue;                           // 退化した三角形
            for (int k=0; k<3; k++) fn[k] /= ln;
            for (int k=0; k<3; k++) {
                if (!_zero_normal(normal[v[k]])) continue;
                normal[v[k]].x = fn[0]; normal[v[k]].y = fn[1]; normal[v[k]].z = fn[2];
                normal[v[k]].n = 1.0;
            }
        }
    }
    for (int i=0; i<num_vertex; i++) {
        if (_zero_normal(normal[i])) { normal[i].x = 0.0; normal[i].y = 0.0; normal[i].z = 1.0; normal[i].n = 1.0;}
    }

    return num;
}


// 重みの補完の格子と距離の計算 (_find_empty_weight_sources())
//
// 格子には，全ての頂点の座標の絶対値の最大値が [1, 2) になるように 2 のべき乗で縮尺した座標を使う (格子の大きさが
// オーバーフローしないように)．縮尺で 0 や非正規化数になる微小な座標は，格子の上では区別できない場合があるが，
// 距離の比較には縮尺しない元の座標を使うので，同じセル (又は近いセル) の中の最近傍は正しく選ぶ．
// 格子の添字は浮動小数点のまま範囲を制限してから整数にする (範囲外の値の int へのキャストは未定義動作)．

/// 距離の比較用の値．通常は距離の二乗 d2 (正規化数) で比べる (fast)．d2 がアンダーフロー (正規化数の最小値未満) 又は
/// オーバーフローする場合は，距離の二乗を m * 2^e (m は [1, 2)) で表して比べる．zero は距離 0．
/// m と e は，差の各成分を最大の成分が [1, 2) になるように 2 のべき乗で縮尺して二乗の和を計算し，その指数を e に移して求める．
/// 2 のべき乗の縮尺は (アンダーフローとオーバーフローが無ければ) 丸めを変えないので，d2 が正規化数の範囲では
/// 両方の表し方の大小 (同じ距離を含む) は一致する．
struct _WDist {
    bool   fast;
    bool   zero;
    double d2;
    int    e;
    double m;
};


/// 距離の二乗 (dx^2 + dy^2 + dz^2) * 2^ex2 の m * 2^e の表現．dx, dy, dz は有限の値
static _WDist  _wdist_scaled(double dx, double dy, double dz, int ex2)
{
    _WDist d = { false, true, 0.0, 0, 0.0 };
    double am = Max(fabs(dx), Max(fabs(dy), fabs(dz)));
    if (am==0.0) return d;
    int    k = ilogb(am);
    double x = ldexp(dx, -k), y = ldexp(dy, -k), z = ldexp(dz, -k);     // 最大の成分は [1, 2)．二乗の和は [1, 12)
    int    q;
    double f = frexp(x*x + y*y + z*z, &q);                             // [0.5, 1) * 2^q
    d.zero = false;
    d.m    = 2.0*f;
    d.e    = 2*k + q - 1 + ex2;
    return d;
}


/// 元の座標の点 w と v の距離の比較用の値．差が double の範囲を超える場合は半分にした座標の差で計算する
static _WDist  _wdist(const double* w, const double* v)
{
    double dx = w[0] - v[0], dy = w[1] - v[1], dz = w[2] - v[2];
    if (std::isfinite(dx) && std::isfinite(dy) && std::isfinite(dz)) {
        double d2 = dx*dx + dy*dy + dz*dz;
        if (d2>=DBL_MIN && d2<=DBL_MAX) {
            _WDist d = { true, false, d2, 0, 0.0 };
            return d;
        }
        if (dx==0.0 && dy==0.0 && dz==0.0) {
            _WDist d = { true, true, 0.0, 0, 0.0 };
            return d;
        }
        return _wdist_scaled(dx, dy, dz, 0);
    }
    dx = 0.5*w[0] - 0.5*v[0];
    dy = 0.5*w[1] - 0.5*v[1];
    dz = 0.5*w[2] - 0.5*v[2];
    return _wdist_scaled(dx, dy, dz, 2);
}


/// fast の値を m * 2^e の表現にする
static _WDist  _wdist_slow(const _WDist& a)
{
    if (!a.fast || a.zero) return a;
    _WDist d = { false, false, 0.0, 0, 0.0 };
    int q;
    double f = frexp(a.d2, &q);
    d.m = 2.0*f;
    d.e = q - 1;
    return d;
}


/// a が b より近いか (同じ距離は false．先に見つけた頂点を選ぶ従来の規則)
static bool  _wdist_less(const _WDist& a, const _WDist& b)
{
    if (b.zero) return false;
    if (a.zero) return true;
    if (a.fast && b.fast) return a.d2<b.d2;
    _WDist x = _wdist_slow(a), y = _wdist_slow(b);
    return x.e<y.e || (x.e==y.e && x.m<y.m);
}


// 探索の打ち切りの判定の余裕 (縮尺した座標．座標は 2 未満なので，添字の計算の丸めの誤差は 2^-49 程度以下)
#define  _WGRID_MARGIN  (1.0/(double)(1LL<<46))


/// 縮尺した座標 v の格子の添字．格子の外の値は端のセルにする．cell は正の有限の値
static int  _wgrid_index(double v, double mn, double cell, int n)
{
    double t = (v - mn)/cell;
    if (!(t>0.0)) return 0;                     // 負の方向の格子の外 (と 0)
    if (t>=(double)(n - 1)) return n - 1;       // 正の方向の格子の外 (Inf を含む)．キャストする前に制限する
    return (int)t;                              // 0 <= t < n-1 なので floor と同じ
}


/// jbxl::FindEmptyWeightSources() の本体．std::bad_alloc は呼び出し元で捕まえる．
static int  _find_empty_weight_sources(MeshFacetNode* facet, std::vector<EmptyWeightSource>& sources)
{
    // llmesh では，どのジョイントにも結び付いていない頂点が含まれる場合がある（重みデータが 0xff だけ）．
    // そのままでは glTF の規格違反となり，スキニングで原点に移動してしまう．DAE では Unity が重みの無い頂点を
    // 警告して，参照しているジョイントの重みを 1 にする．
    // 重みの無い FACET (weight_value==NULL) の頂点も対象にする．
    sources.clear();
    struct WPoint { MeshFacetNode* facet; int index; double p[3];};      // p: 元の座標 (距離の比較に使う)
    std::vector<WPoint> weighted, empty;

    for (MeshFacetNode* fp=facet; fp!=NULL; fp=fp->next) {
        if (fp->num_vertex>0 && fp->vertex_value==NULL) {
            PRINT_MESG("JBXL::FillEmptyWeights: ERROR: vertex data is lost.\n");
            return JBXL_NODATA;
        }
        for (int i=0; i<fp->num_vertex; i++) {
            long long total = 0;
            if (fp->weight_value!=NULL) {
                int jnum = fp->weight_value[i].get_size();
                for (int j=0; j<jnum; j++) total += fp->weight_value[i].get_value(j);
            }
            WPoint wp = { fp, i, {0.0, 0.0, 0.0} };
            if (total>0) weighted.push_back(wp);
            else         empty.push_back(wp);
        }
    }
    if (empty.empty()) return 0;
    if (weighted.empty()) return 1;
    // 格子の要素 (int) と補完した数 (int) が桁あふれしないこと (頂点の数が int の範囲を超える場合は作業できない)
    if (weighted.size()>(size_t)0x7fffffff || empty.size()>(size_t)0x7fffffff) {
        PRINT_MESG("JBXL::FillEmptyWeights: ERROR: too many vertexes.\n");
        return JBXL_ERROR;
    }

    // 座標が有限であること．全ての座標の絶対値の最大値で縮尺する (2 のべき乗)
    double amax = 0.0;
    for (int pass=0; pass<2; pass++) {
        std::vector<WPoint>& pts = (pass==0) ? weighted : empty;
        for (size_t k=0; k<pts.size(); k++) {
            const Vector<double>& v = pts[k].facet->vertex_value[pts[k].index];
            if (!std::isfinite(v.x) || !std::isfinite(v.y) || !std::isfinite(v.z)) {
                PRINT_MESG("JBXL::FillEmptyWeights: ERROR: vertex coordinate is not finite.\n");
                return JBXL_ERROR;
            }
            amax = Max(amax, Max(fabs(v.x), Max(fabs(v.y), fabs(v.z))));
        }
    }
    int sexp = (amax>0.0) ? -ilogb(amax) : 0;
    for (int pass=0; pass<2; pass++) {
        std::vector<WPoint>& pts = (pass==0) ? weighted : empty;
        for (size_t k=0; k<pts.size(); k++) {
            const Vector<double>& v = pts[k].facet->vertex_value[pts[k].index];
            pts[k].p[0] = v.x;
            pts[k].p[1] = v.y;
            pts[k].p[2] = v.z;
        }
    }

    // 重みを持つ頂点を格子に登録する (格子は縮尺した座標)
    double vmin[3], vmax[3];
    for (int a=0; a<3; a++) vmin[a] = vmax[a] = ldexp(weighted[0].p[a], sexp);
    for (size_t k=1; k<weighted.size(); k++) {
        for (int a=0; a<3; a++) {
            double sv = ldexp(weighted[k].p[a], sexp);
            vmin[a] = Min(vmin[a], sv);
            vmax[a] = Max(vmax[a], sv);
        }
    }
    int div = (int)ceil(cbrt((double)weighted.size()));
    if (div<1)   div = 1;
    if (div>128) div = 128;
    double size[3] = { vmax[0]-vmin[0], vmax[1]-vmin[1], vmax[2]-vmin[2] };     // 縮尺した座標なので 4 未満
    double cell = Max(size[0], Max(size[1], size[2]))/div;
    if (!(cell>0.0)) cell = 1.0;
    int nc[3];
    for (int a=0; a<3; a++) {
        double q = size[a]/cell;
        int na = (q>=(double)div) ? div : (int)q;          // キャストする前に制限する
        nc[a] = Min(na + 1, div + 1);
    }

    std::vector<std::vector<int> > grid((size_t)nc[0]*nc[1]*nc[2]);

    for (size_t k=0; k<weighted.size(); k++) {
        const double* v = weighted[k].p;
        int gx = _wgrid_index(ldexp(v[0], sexp), vmin[0], cell, nc[0]);
        int gy = _wgrid_index(ldexp(v[1], sexp), vmin[1], cell, nc[1]);
        int gz = _wgrid_index(ldexp(v[2], sexp), vmin[2], cell, nc[2]);
        grid[((size_t)gz*nc[1] + gy)*nc[0] + gx].push_back((int)k);
    }

    // 重みの無い頂点毎に，最も近い重みを持つ頂点を探す（格子を内側から外側へ探索する）
    sources.reserve(empty.size());
    for (size_t e=0; e<empty.size(); e++) {
        const double* v = empty[e].p;
        int gx = _wgrid_index(ldexp(v[0], sexp), vmin[0], cell, nc[0]);
        int gy = _wgrid_index(ldexp(v[1], sexp), vmin[1], cell, nc[1]);
        int gz = _wgrid_index(ldexp(v[2], sexp), vmin[2], cell, nc[2]);
        int    best = -1;
        _WDist best_d = { true, true, 0.0, 0, 0.0 };
        int    maxr = Max(nc[0], Max(nc[1], nc[2]));
        for (int r=0; r<=maxr; r++) {
            // 半径 r の殻のセルを調べる
            for (int z=gz-r; z<=gz+r; z++) {
                if (z<0 || z>=nc[2]) continue;
                for (int y=gy-r; y<=gy+r; y++) {
                    if (y<0 || y>=nc[1]) continue;
                    for (int x=gx-r; x<=gx+r; x++) {
                        if (x<0 || x>=nc[0]) continue;
                        if (abs(x-gx)!=r && abs(y-gy)!=r && abs(z-gz)!=r) continue;
                        std::vector<int>& bucket = grid[((size_t)z*nc[1] + y)*nc[0] + x];
                        for (size_t b=0; b<bucket.size(); b++) {
                            // 元の座標で比べる．距離の二乗が正規化数の範囲なら，そのまま比べる (_wdist() と同じ結果)
                            const double* w = weighted[bucket[b]].p;
                            double dx = w[0] - v[0], dy = w[1] - v[1], dz = w[2] - v[2];
                            double d2 = dx*dx + dy*dy + dz*dz;
                            if (d2>=DBL_MIN && d2<=DBL_MAX && best>=0 && best_d.fast && !best_d.zero) {
                                if (d2<best_d.d2) { best = bucket[b]; best_d.d2 = d2;}
                                continue;
                            }
                            _WDist d = _wdist(w, v);
                            if (best<0 || _wdist_less(d, best_d)) { best = bucket[b]; best_d = d;}
                        }
                    }
                }
            }
            // 半径 r の殻より外側のセルは，縮尺した座標で距離が r*cell 以上ある（v が格子の外にある場合も含めて安全側）．
            // 添字の計算の丸めでセルの境界の点が隣のセルに入る場合に備えて，_WGRID_MARGIN だけ小さい値で判定する．
            // 元の座標の距離に戻して (2^-sexp) best と比べる
            if (best>=0) {
                double lim = r*cell - _WGRID_MARGIN;
                if (lim>0.0 && !_wdist_less(_wdist_scaled(lim, 0.0, 0.0, -2*sexp), best_d)) break;
            }
        }
        if (best<0) {       // weighted が空でなければ，全セルを調べるので起きない
            PRINT_MESG("JBXL::FillEmptyWeights: ERROR: nearest weighted vertex is not found. this is coding miss!\n");
            sources.clear();
            return JBXL_ERROR;
        }
        EmptyWeightSource src = { empty[e].facet, empty[e].index, weighted[best].facet, weighted[best].index };
        sources.push_back(src);
    }
    return 0;
}


/**
int  jbxl::FindEmptyWeightSources(MeshFacetNode* facet, std::vector<EmptyWeightSource>& sources)

FillEmptyWeights() の補完元の選択だけを行う．SHELL（facet のリスト）の中で重みを持たない（重みの合計が 0 の）頂点ごとに，
最も近い（メッシュ座標で）重みを持つ頂点を sources に返す (補完先の順番は FACET と頂点の順)．重みは変更しない．
補完後の重みの総量を，複製する前に呼出し側で検査するために使う (FBXData)．

@param      facet    SHELL の FACET のリスト
@param[out] sources  補完先と補完元の頂点の組の格納先
@retval  0  正常．補完する頂点が無い場合は sources は空．
@retval  1  SHELL の中に重みを持つ頂点が無い．sources は空．
@retval JBXL_MALLOC_ERROR  作業領域を確保できない．sources は空．
@retval JBXL_NODATA        頂点の領域が無い．sources は空．
@retval JBXL_ERROR         頂点の数が int の範囲を超える，又は頂点の座標が有限でない．sources は空．
*/
int  jbxl::FindEmptyWeightSources(MeshFacetNode* facet, std::vector<EmptyWeightSource>& sources)
{
    try {
        return _find_empty_weight_sources(facet, sources);
    }
    catch (const std::bad_alloc&) {
        sources.clear();
        PRINT_MESG("JBXL::FillEmptyWeights: ERROR: no more memory.\n");
    }
    return JBXL_MALLOC_ERROR;
}


/**
int  jbxl::CopyEmptyWeights(const std::vector<EmptyWeightSource>& sources)

FindEmptyWeightSources() の結果に従って，補完元の頂点の重みの配列を補完先の頂点に複製する．
補完先の FACET の weight_value が NULL の場合は確保する．補完した頂点の数を表示する (従来の FillEmptyWeights() と同じ)．

@param  sources  FindEmptyWeightSources() の結果
@retval  0  正常
@retval JBXL_MALLOC_ERROR  確保に失敗した．エラーを表示する．重みは一部だけ書き換えられている．
*/
int  jbxl::CopyEmptyWeights(const std::vector<EmptyWeightSource>& sources)
{
    int ret    = 0;
    int filled = 0;
    for (size_t e=0; e<sources.size(); e++) {
        MeshFacetNode* ef = sources[e].dst_facet;
        if (ef->weight_value==NULL) {
            ef->weight_value = newArray<ArrayParam<int> >(ef->num_vertex);
            if (ef->weight_value==NULL) {
                PRINT_MESG("JBXL::FillEmptyWeights: ERROR: no more memory.\n");
                ret = JBXL_MALLOC_ERROR;
                break;
            }
        }
        ArrayParam<int>& src = sources[e].src_facet->weight_value[sources[e].src_index];
        if (!ef->weight_value[sources[e].dst_index].dup(src, true)) {
            PRINT_MESG("JBXL::FillEmptyWeights: ERROR: no more memory.\n");
            ret = JBXL_MALLOC_ERROR;
            break;
        }
        filled++;
    }

    if (filled>0) {
        PRINT_MESG("JBXL::FillEmptyWeights: weights of %d vertexes without weights are copied from the nearest vertexes.\n", filled);
    }
    return ret;
}


/**
int  jbxl::FillEmptyWeights(MeshFacetNode* facet)

SHELL（facet のリスト）の中で重みを持たない（重みの合計が 0 の）頂点に，最も近い（メッシュ座標で）重みを持つ頂点の重みをコピーする．
GLTFData::fillEmptyWeights() の処理を，DAE (ColladaXML) と共通に使えるように移したもの．
補完元の選択 (FindEmptyWeightSources()) と複製 (CopyEmptyWeights()) を続けて行う．選択の規則 (同じ距離の場合を含む) は従来と同じ．
格子の計算は縮尺した座標で行い，範囲外の値を整数にキャストしない．有限でない座標がある場合はエラーにする．

@param  facet  SHELL の facet のリストの先頭．facet の weight_value は書き換えられる．

@retval  0  正常．すべての頂点が重みを持つ．
@retval  1  SHELL の中に重みを持つ頂点が無い．何もしない．
@retval 負の値  FindEmptyWeightSources()，CopyEmptyWeights() のエラー番号．エラーを表示する．
            JBXL_MALLOC_ERROR の場合，facet の weight_value は一部だけ書き換えられている．
*/
int  jbxl::FillEmptyWeights(MeshFacetNode* facet)
{
    // 作業領域 (std::vector) の確保に失敗した場合は JBXL_MALLOC_ERROR を返す（Debug 版の std::vector はコンストラクタでも確保する）．
    try {
        std::vector<EmptyWeightSource> sources;
        int ret = FindEmptyWeightSources(facet, sources);
        if (ret!=0) return ret;
        return CopyEmptyWeights(sources);
    }
    catch (const std::bad_alloc&) {
        PRINT_MESG("JBXL::FillEmptyWeights: ERROR: no more memory.\n");
    }
    return JBXL_MALLOC_ERROR;
}

