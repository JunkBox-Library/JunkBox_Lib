#ifndef  __JBXL_SMTP_TOOLS_H_
#define  __JBXL_SMTP_TOLLS_H_

/**
@brief   SMTP のコマンドの解析と，メール本文の終わりの検出を行う関数の宣言
@file    smtp_tool.h
@author  Fumi.Iseki (C)
@date    2005/12/25
*/

#include  "protocol.h"


char*  get_smtp_rcpt(char* mesg);
char*  get_smtp_mailbox(char* mesg);
int    is_smtp_onecommand(char* mesg, char* com);

int    smtp_check_dot(char* mesg); 
int    smtp_check_dot_r(char* mesg, int* state);


#endif

