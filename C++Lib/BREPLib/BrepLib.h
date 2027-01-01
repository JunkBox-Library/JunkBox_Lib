#ifndef  __JBXL_BREPLIB_H_
#define  __JBXL_BREPLIB_H_

/**
@brief    BREP (Boundary REPresentation model) の Solid のリストを扱うクラス BrepSolidList の宣言
@file     BrepLib.h
@version  2.2.0
@author   Fumi.Iseki
@date     2026/12/29

メッシュデータを Solid として集め，まとめて STL ファイルに出力するために使用する．BREPLib の版番号もここで定義する．

@attention
注：Octreeのポリゴンの衝突検出は高速化が不十分．
*/

#include  "TriBrep.h"
#include  "MeshObjectData.h"


#define  BREPLIB_VERSION    "v2.2.0   '26 12/29"
#define  BREPLIB_NAME       "BREPLib" 
#define  BREPLIB_COPYRIGHT  "by Fumi.Iseki 2003" 


namespace jbxl {


/// Solid のリスト．MeshObjectData を追加し，まとめて STL ファイルに出力する．
class  BrepSolidList
{
public:
    BrepSolidList(void) { init();}
    virtual ~BrepSolidList(void);

public:
    BREP_SOLID_LIST solid_list;

public:
    void    init (void);
    void    clear(void);
    void    free (void);

public:
    int     addShell(MeshObjectData* mesh)  { return addSolid(mesh);}   ///< 有効なファセットの数を返す
    int     addSolid (MeshObjectData* mesh);                            ///< 有効なファセットの数を返す
    void    closeSolid(void) {}
    bool    outputFile(const char* fn, const char* path=NULL, bool asciifile=true);    ///< 失敗した場合は false

    BREP_SOLID*  getMerge(CVCounter* counter=NULL);
};


inline void  freeBrepSolidList(BrepSolidList*& solids) { if(solids!=NULL){ solids->free(); delete solids; solids=NULL;} }



}       // namespace


#endif
