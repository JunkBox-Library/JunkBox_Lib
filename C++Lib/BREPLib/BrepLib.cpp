/**
@brief   メッシュデータから BREP の Solid のリストを作り，STL ファイルへ出力するクラス BrepSolidList の実装
@file    BrepLib.cpp
@author  Fumi.Iseki (C)

MeshObjectData を三角形の Solid に変換して追加し，リストの全ての Solid をアスキー形式またはバイナリ形式の STL に出力する．
*/

#include "BrepLib.h"
#include <cmath>


using namespace jbxl;


///////////////////////////////////////////////////////////////////////////////////////////////////
// BrepSolidList
//

BrepSolidList::~BrepSolidList(void)
{
    DEBUG_INFO("INFO: DESTRUCTOR: BrepSolidList");
}


/// リストを空にする．登録されている Solid は解放しない．
void  BrepSolidList::init(void)
{
    solid_list.clear();
}


/// 登録されている Solid を全て解放し，リストを空にする．
void  BrepSolidList::free(void)
{
    BREP_SOLID_LIST::iterator isolid;
    for (isolid=solid_list.begin(); isolid!=solid_list.end(); isolid++) freeBrepSolid(*isolid);

    solid_list.clear();
}


/// 登録されている Solid のデータを解放し，リストを空にする．Solid のオブジェクト自体は解放しない．
void  BrepSolidList::clear(void)
{
    BREP_SOLID_LIST::iterator isolid;
    for (isolid=solid_list.begin(); isolid!=solid_list.end(); isolid++) (*isolid)->FreeData();

    solid_list.clear();
}



////////////////////////////////////////////////////////////////////////////////////////
//

/*
データにソリッドを追加する．
*/
int  BrepSolidList::addSolid(MeshObjectData* mesh)
{
    if (mesh==NULL) return 0;

    Vector<double> vertex[3];
    Vector<double> normal[3];

    BREP_SOLID* solid = new BREP_SOLID();
    BREP_SHELL* shell = new BREP_SHELL(solid);

    MeshFacetNode* node = mesh->facet;
    while (node!=NULL) {
        if (node->data_index==NULL || node->vertex_value==NULL || node->normal_value==NULL) {
            node = node->next;
            continue;
        }
        //
        for (int num = 0; num < node->num_index - 2; num += 3) {
            int  idx0 = node->data_index[num];
            int  idx1 = node->data_index[num+1];
            int  idx2 = node->data_index[num+2];
            if (idx0<0 || idx0>=node->num_vertex || idx1<0 || idx1>=node->num_vertex ||
                idx2<0 || idx2>=node->num_vertex) continue;                            // 不正なインデックス

            BREP_FACET* facet = new BREP_FACET(shell);

            vertex[0] = node->vertex_value[idx0];
            vertex[1] = node->vertex_value[idx1];
            vertex[2] = node->vertex_value[idx2];
            normal[0] = node->normal_value[idx0];
            normal[1] = node->normal_value[idx1];
            normal[2] = node->normal_value[idx2];

            BREP_CONTOUR* contour = CreateContourByVector(facet, vertex, normal, NULL, NULL, false);
            if (contour!=NULL) {
                solid->contours.push_back(contour);
            }
            else {
                deleteNull(facet);
            }
        }
        node = node->next;
    }

    int fno = CloseTriSolid(solid, false, NULL);
    solid->facetno = fno;

    //
    if (mesh->affineTrans!=NULL) {
        long int  vnum;
        BREP_VERTEX** vertex_data = GetOctreeVertices(solid->octree, &vnum);
        if (vertex_data!=NULL) {
            for (long int i=0; i<vnum; i++) {
                vertex_data[i]->point  = mesh->affineTrans->execTrans (vertex_data[i]->point);
                vertex_data[i]->normal = mesh->affineTrans->execRotation(vertex_data[i]->normal);
            }
            ::free(vertex_data);
        }
    }

    solid_list.push_back(solid);

    return fno;
}


/**
出力する全てのソリッドの面 (contour) の 3 頂点の座標と法線 (getMerge() が使う値) が有限であることを調べる．
getMerge() で面を作り直す前に調べる (作り直しでは有限でない面が黙って落ちるので)．
@retval  1  全て有限 (面が無い場合を含む)
@retval  0  有限でない値 (NaN，Inf) がある
@retval -1  ソリッド，面，wing，頂点のポインタが欠けている (不整合)
*/
static int  _brep_solid_list_finite(BREP_SOLID_LIST& solid_list)
{
    BREP_SOLID_LIST::iterator isolid;
    for (isolid=solid_list.begin(); isolid!=solid_list.end(); isolid++) {
        if (*isolid==NULL) return -1;
        BREP_CONTOUR_LIST::iterator icon;
        for (icon=(*isolid)->contours.begin(); icon!=(*isolid)->contours.end(); icon++) {
            if (*icon==NULL) return -1;
            BREP_WING* wing = (*icon)->wing;
            for (int i=0; i<3; i++) {
                if (wing==NULL || wing->vertex==NULL) return -1;
                const Vector<double>& p = wing->vertex->point;
                const Vector<double>& n = wing->vertex->normal;
                if (!std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(p.z)) return 0;
                if (!std::isfinite(n.x) || !std::isfinite(n.y) || !std::isfinite(n.z)) return 0;
                wing = wing->next;
            }
        }
    }
    return 1;
}


/**
bool  BrepSolidList::outputFile(const char* fname, const char* path, bool ascii)

全てのソリッドを1つの STL ファイル (path + 正規化した fname，拡張子は .stl) に出力する．
ソリッドが無い場合も，従来どおり面の数が 0 の STL を出力する．書き込みは writeSTLFileA()/writeSTLFileB() (SafeOutputFile)．
面を作り直す (getMerge()) 前に，全ての面の頂点の座標と法線が有限であることを調べる．有限でない値があれば何も出力しない
(既存のファイルは変わらない)．縮退した面などの作り直しの従来の扱いは変えない．

@param  fname  ファイル名
@param  path   出力先のディレクトリ．NULL の場合はカレントディレクトリ
@param  ascii  true: アスキー形式，false: バイナリ形式
@retval true   出力した
@retval false  ファイル名が NULL，作業領域を確保できない，有限でない値 (NaN，Inf) がある，又はファイルの出力に失敗した
*/
bool  BrepSolidList::outputFile(const char* fname, const char* path, bool ascii)
{
    if (fname==NULL) {
        PRINT_MESG("BrepSolidList::outputFile: ERROR: file name is NULL.\n");
        return false;
    }
    char* packname = pack_head_tail_char(get_file_name(fname), ' ');
    if (packname==NULL) {
        PRINT_MESG("BrepSolidList::outputFile: ERROR: no more memory.\n");
        return false;
    }
    Buffer file_name = make_Buffer_bystr(packname);
    ::free(packname);
    if (file_name.buf==NULL) {
        PRINT_MESG("BrepSolidList::outputFile: ERROR: no more memory.\n");
        return false;
    }
    //
    canonical_filename_Buffer(&file_name, TRUE);
    if (file_name.buf[0]=='.') file_name.buf[0] = '_';

    Buffer out_path;
    if (path==NULL) out_path = make_Buffer_bystr("./");
    else            out_path = make_Buffer_bystr(path);
    if (out_path.buf==NULL || cat_Buffer(&file_name, &out_path)<0) {
        PRINT_MESG("BrepSolidList::outputFile: ERROR: no more memory.\n");
        free_Buffer(&file_name);
        free_Buffer(&out_path);
        return false;
    }
    change_file_extension_Buffer(&out_path, ".stl");

    int fin = _brep_solid_list_finite(solid_list);
    if (fin!=1) {
        if (fin==0) PRINT_MESG("BrepSolidList::outputFile: ERROR: vertex or normal is not finite. (%s)\n", (char*)out_path.buf);
        else        PRINT_MESG("BrepSolidList::outputFile: ERROR: invalid solid data. (%s)\n", (char*)out_path.buf);
        free_Buffer(&file_name);
        free_Buffer(&out_path);
        return false;
    }

    bool ret = false;
    BREP_SOLID* solid = NULL;
    try {
        solid = getMerge(NULL);
    }
    catch (std::bad_alloc&) {
        solid = NULL;
    }
    if (solid!=NULL) {
        int nn;
        if (ascii) nn = writeSTLFileA((char*)out_path.buf, solid);
        else       nn = writeSTLFileB((char*)out_path.buf, solid);
        ret = (nn>=0);
        delete solid;
    }
    else {
        PRINT_MESG("BrepSolidList::outputFile: ERROR: failed to merge the solids. (%s)\n", (char*)out_path.buf);
    }

    free_Buffer(&file_name);
    free_Buffer(&out_path);
    return ret;
}


BREP_SOLID*  BrepSolidList::getMerge(CVCounter* counter)
{
    BREP_SOLID* solid  = new BREP_SOLID();
    BREP_SHELL* shell  = new BREP_SHELL(solid);

    // Counter
    if (counter!=NULL) {
        int maxnum = 0;
        BREP_SOLID_LIST::iterator isolid;
        for (isolid=solid_list.begin(); isolid!=solid_list.end(); isolid++){
            BREP_CONTOUR_LIST::iterator icon;
            for (icon=(*isolid)->contours.begin(); icon!=(*isolid)->contours.end(); icon++){
                maxnum++;
            }
        }
        counter->GetUsableCounter();
        counter->Start(maxnum);
    }

    BREP_SOLID_LIST::iterator isolid;
    for (isolid=solid_list.begin(); isolid!=solid_list.end(); isolid++){
        //
        BREP_CONTOUR_LIST::iterator icon;
        for (icon=(*isolid)->contours.begin(); icon!=(*isolid)->contours.end(); icon++){
            Vector<double> vect[3];
            Vector<double> norm[3];
            //
            BREP_WING* wing = (*icon)->wing;
            for (int i=0; i<3; i++) {
                vect[i] = wing->vertex->point;
                norm[i] = wing->vertex->normal;
                wing = wing->next;
            }
            //
            BREP_FACET* facet = new BREP_FACET(shell);
            BREP_CONTOUR* contour = CreateContourByVector(facet, vect, norm, NULL, NULL, false);
            if (contour!=NULL) solid->contours.push_back(contour);
            else  deleteNull(facet);
            //
            if (counter!=NULL) counter->StepIt();
        }
    }

    int fno = CloseTriSolid(solid, false, NULL);
    solid->facetno = fno;

    return solid;
}
