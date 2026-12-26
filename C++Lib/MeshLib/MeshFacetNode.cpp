/**
@brief    Mesh Facet Node用 ツール
@file     MeshFacetNode.cpp
@author   Fumi.Iseki (C)
*/

#include  "MeshFacetNode.h"
#include  <vector>
#include  <new>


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
法線ベクトルが計算されていない場合（ipnrmがNULLの場合），法線ベクトルを計算する．@n
頂点数が多い場合は，処理に時間が掛かる．@n

@param impvtx インポートする頂点の座標データ．（必須）
@param impnrm インポートする法線ベクトルデータ．NULLの場合，再計算が行われる．（オプション）
@param impmap インポートする頂点のUVマップデータ．（オプション）
@param impmap インポートする頂点の重みデータ．（オプション）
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


// jbxl::FillEmptyWeights() の本体．std::bad_alloc は呼び出し元の FillEmptyWeights() で捕まえる．
static int  _fill_empty_weights(MeshFacetNode* facet)
{
    // llmesh では，どのジョイントにも結び付いていない頂点が含まれる場合がある（重みデータが 0xff だけ）．
    // そのままでは glTF の規格違反となり，スキニングで原点に移動してしまう．DAE では Unity が重みの無い頂点を
    // 警告して，参照しているジョイントの重みを 1 にする．
    // 重みの無い FACET (weight_value==NULL) の頂点も対象にする．
    struct WPoint { MeshFacetNode* facet; int index;};
    std::vector<WPoint> weighted, empty;

    for (MeshFacetNode* fp=facet; fp!=NULL; fp=fp->next) {
        for (int i=0; i<fp->num_vertex; i++) {
            long long total = 0;
            if (fp->weight_value!=NULL) {
                int jnum = fp->weight_value[i].get_size();
                for (int j=0; j<jnum; j++) total += fp->weight_value[i].get_value(j);
            }
            WPoint wp = { fp, i };
            if (total>0) weighted.push_back(wp);
            else         empty.push_back(wp);
        }
    }
    if (empty.empty()) return 0;
    if (weighted.empty()) return 1;

    // 重みを持つ頂点を格子に登録する
    Vector<double> vmin = weighted[0].facet->vertex_value[weighted[0].index];
    Vector<double> vmax = vmin;
    for (size_t k=1; k<weighted.size(); k++) {
        Vector<double> v = weighted[k].facet->vertex_value[weighted[k].index];
        vmin.x = Min(vmin.x, v.x); vmin.y = Min(vmin.y, v.y); vmin.z = Min(vmin.z, v.z);
        vmax.x = Max(vmax.x, v.x); vmax.y = Max(vmax.y, v.y); vmax.z = Max(vmax.z, v.z);
    }
    int div = (int)ceil(cbrt((double)weighted.size()));
    if (div<1)   div = 1;
    if (div>128) div = 128;
    double size[3] = { vmax.x-vmin.x, vmax.y-vmin.y, vmax.z-vmin.z };
    double cell = Max(size[0], Max(size[1], size[2]))/div;
    if (cell<=0.0) cell = 1.0;
    int nc[3];
    for (int a=0; a<3; a++) nc[a] = Min((int)(size[a]/cell) + 1, div + 1);

    std::vector<std::vector<int> > grid((size_t)nc[0]*nc[1]*nc[2]);

    #define _WGRID_IDX(v, a, mn)  Max(0, Min(nc[a]-1, (int)floor(((v) - (mn))/cell)))
    for (size_t k=0; k<weighted.size(); k++) {
        Vector<double> v = weighted[k].facet->vertex_value[weighted[k].index];
        int gx = _WGRID_IDX(v.x, 0, vmin.x), gy = _WGRID_IDX(v.y, 1, vmin.y), gz = _WGRID_IDX(v.z, 2, vmin.z);
        grid[((size_t)gz*nc[1] + gy)*nc[0] + gx].push_back((int)k);
    }

    // 重みの無い頂点毎に，最も近い重みを持つ頂点を探す（格子を内側から外側へ探索する）
    int ret    = 0;
    int filled = 0;
    for (size_t e=0; e<empty.size(); e++) {
        Vector<double> v = empty[e].facet->vertex_value[empty[e].index];
        int gx = _WGRID_IDX(v.x, 0, vmin.x), gy = _WGRID_IDX(v.y, 1, vmin.y), gz = _WGRID_IDX(v.z, 2, vmin.z);
        int    best = -1;
        double best_d2 = 0.0;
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
                            Vector<double> w = weighted[bucket[b]].facet->vertex_value[weighted[bucket[b]].index];
                            double d2 = (w.x-v.x)*(w.x-v.x) + (w.y-v.y)*(w.y-v.y) + (w.z-v.z)*(w.z-v.z);
                            if (best<0 || d2<best_d2) { best = bucket[b]; best_d2 = d2;}
                        }
                    }
                }
            }
            // 半径 r の殻より外側のセルは，距離が r*cell 以上ある（v が格子の外にある場合も含めて安全側）
            if (best>=0 && sqrt(best_d2)<=r*cell) break;
        }
        if (best<0) {       // weighted が空でなければ，全セルを調べるので起きない
            PRINT_MESG("JBXL::FillEmptyWeights: ERROR: nearest weighted vertex is not found. this is coding miss!\n");
            ret = -1;
            break;
        }

        MeshFacetNode* ef = empty[e].facet;
        if (ef->weight_value==NULL) {
            ef->weight_value = newArray<ArrayParam<int> >(ef->num_vertex);
            if (ef->weight_value==NULL) {
                PRINT_MESG("JBXL::FillEmptyWeights: ERROR: no more memory.\n");
                ret = -1;
                break;
            }
        }
        ArrayParam<int>& src = weighted[best].facet->weight_value[weighted[best].index];
        if (!ef->weight_value[empty[e].index].dup(src, true)) {
            PRINT_MESG("JBXL::FillEmptyWeights: ERROR: no more memory.\n");
            ret = -1;
            break;
        }
        filled++;
    }
    #undef _WGRID_IDX

    if (filled>0) {
        PRINT_MESG("JBXL::FillEmptyWeights: weights of %d vertexes without weights are copied from the nearest vertexes.\n", filled);
    }
    return ret;
}


/**
int  jbxl::FillEmptyWeights(MeshFacetNode* facet)

SHELL（facet のリスト）の中で重みを持たない（重みの合計が 0 の）頂点に，最も近い（メッシュ座標で）重みを持つ頂点の重みをコピーする．
GLTFData::fillEmptyWeights() の処理を，DAE (ColladaXML) と共通に使えるように移したもの．処理の内容は変えていない．
作業領域の確保で std::bad_alloc が発生した場合に -1 を返すことだけを追加した（従来は例外がそのまま呼び出し元へ伝わっていた）．

@param  facet  SHELL の facet リストの先頭．facet の weight_value は書き換えられる．

@retval  0  正常．すべての頂点が重みを持つ．
@retval  1  SHELL の中に重みを持つ頂点が無い．何もしない．
@retval -1  作業領域を確保できない．エラーを表示する．facet の weight_value は一部だけ書き換えられている．
*/
int  jbxl::FillEmptyWeights(MeshFacetNode* facet)
{
    // 作業領域 (std::vector) の確保に失敗した場合は -1 を返す（Debug 版の std::vector はコンストラクタでも確保する）．
    try {
        return _fill_empty_weights(facet);
    }
    catch (const std::bad_alloc&) {
        PRINT_MESG("JBXL::FillEmptyWeights: ERROR: no more memory.\n");
    }
    return -1;
}

