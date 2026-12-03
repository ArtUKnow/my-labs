#ifndef IR_TEXT_H
#define IR_TEXT_H
#include <stddef.h>
#include <stdint.h>
#include <vector>
typedef void (*IrTokenCallback)(const char *, size_t, void *);
void ir_tokenize(const std::vector<char> &text, IrTokenCallback callback, void *context);
void ir_stem(char *token);
uint64_t ir_normalization_signature(int mode);

void ir_lemma(char *token);

bool ir_lemma_copy(const char *input, char *output, size_t capacity);
int ir_tokenizer_main(int argc, char **argv);
int ir_stem_main(int argc, char **argv);
int ir_zipf_main(int argc, char **argv);
int ir_text_main(int argc, char **argv);
int ir_text_tests();
int ir_evaluate_main(int argc, char **argv);
int ir_tokenizer_tests();
int ir_stemmer_tests();
int ir_zipf_tests();
#endif
