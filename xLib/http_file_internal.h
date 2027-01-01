#ifndef JBXL_HTTP_FILE_INTERNAL_H
#define JBXL_HTTP_FILE_INTERNAL_H

/**
@brief    HTTP/HTTPS ツールの内部用ヘッダ（利用者は使用しない）
@file     http_file_internal.h
*/

#include "http_tool.h"

// 出力は初期化済みの Buffer を渡す．戻り値にかかわらず呼出し側で解放する．
int prepare_http_file_message(tList* pl, const char* fname, Buffer* header, Buffer* body);

// 受信したデータを呼出し側の fp に全て書き込む．fp が NULL なら何もしない．0: 成功，JBXL_FILE_WRITE_ERROR: 失敗
int write_http_file(const unsigned char* data, int size, FILE* fp);

typedef int (*http_chunk_reader)(int sock, void* context, Buffer* buf, int tm);
int read_http_body_length(tList* list, int* length);
int read_http_chunks(int sock, void* context, http_chunk_reader read_chunk, Buffer* buf, int tm, FILE* fp, int* state);

// ヘッダの終わり（空行）まで受信してから分解する．recv_http_header() と recv_https_header() の本体．
int find_http_header_end(const unsigned char* data, int len);
int read_http_header(int sock, void* context, http_chunk_reader reader, tList** pl, int* len, int tm, FILE* fp, int* state, int recv_error);

#endif

