#ifndef IR_TOKENIZER_TEXT_INPUT_H
#define IR_TOKENIZER_TEXT_INPUT_H
#include <stdio.h>
#include <vector>
struct IrArticle;
bool ir_tokenizer_read(FILE *input, std::vector<char> &text);
bool ir_tokenizer_read_document(const char *path, std::vector<char> &text);
bool ir_tokenizer_read_article(const IrArticle &article, std::vector<char> &text);
#endif
