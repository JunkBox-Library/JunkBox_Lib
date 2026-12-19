#ifndef JBXL_HTTP_FILE_INTERNAL_H
#define JBXL_HTTP_FILE_INTERNAL_H

#include "http_tool.h"

// 出力は初期化済みの Buffer を渡す．戻り値にかかわらず呼出し側で解放する．
int prepare_http_file_message(tList* pl, const char* fname, Buffer* header, Buffer* body);

typedef int (*http_chunk_reader)(int sock, void* context, Buffer* buf, int tm);
int read_http_body_length(tList* list, int* length);
int read_http_chunks(int sock, void* context, http_chunk_reader read_chunk, Buffer* buf, int tm, FILE* fp, int* state);

#endif

