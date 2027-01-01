#ifndef  __JBXL_CPP_COMMONPP_HEADER_
#define  __JBXL_CPP_COMMONPP_HEADER_

/**
@brief    C++ ライブラリ共通の基本ヘッダ．NULL の判定と，ポインタを解放して NULL にするテンプレートを定義する
@file     common++.h
@author   Fumi.Iseki (C)
*/

#ifndef CPLUSPLUS
    #define CPLUSPLUS
#endif

#include "common.h"
#include <string>
#include <new>

//
namespace jbxl {


///
/// case of C, isNull() is ormal function, see tools.h
///
inline  bool  isNull(void* p) {
    if (p==NULL) return true;

#ifdef WIN32
    if (p==WIN_DD_NULL) return true;
#endif
    
    return false;
}

#ifdef freeNull  // for C
#undef freeNull
#endif
template <typename T> inline void   freeNull(T& p) { if (!jbxl::isNull(p)) ::free(p); p = (T)NULL;}

template <typename T> inline void deleteNull(T& p) { delete p; p = (T)NULL;}

/// new[] で確保したクラス型の配列を delete[] で解放し，NULL にする．
template <typename T> inline void deleteArrayNull(T*& p) { if (p!=NULL) delete[] p; p = NULL;}

/// クラス型の配列を new[] で確保する．失敗した場合は NULL を返す（例外は投げない）．n が 0以下の場合も NULL．
template <typename T> inline T* newArray(int n) { if (n<=0) return NULL; return new (std::nothrow) T[n];}


#ifndef WIN32
    #ifndef BOOL
        #define BOOL int
    #endif
#endif


}       // namespace


#endif
