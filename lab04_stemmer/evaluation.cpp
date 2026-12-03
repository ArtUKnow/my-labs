#include "text.h"
#include "index.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <unistd.h>
int ir_evaluate_main(int argc, char **argv) {
    if (argc != 5 && argc != 7) {
        fprintf(stderr,
                "usage: evaluate INDEX QUERIES_TSV QRELS_TSV OUTPUT_JSON [--order relevance|id]\n");
        return 2;
    }
    const char *order = argc == 7 ? argv[6] : "relevance";
    if ((argc == 7 && strcmp(argv[5], "--order")) ||
        (strcmp(order, "id") && strcmp(order, "relevance")))
        return 2;
    FILE *queries = fopen(argv[2], "r"), *relevance = fopen(argv[3], "r"),
         *output = fopen(argv[4], "w");
    if (!queries || !relevance || !output) {
        perror("evaluate files");
        return 1;
    }
    char *line = NULL;
    size_t capacity = 0;
    unsigned total = 0;
    double sum_p = 0, sum_r = 0, sum_ndcg = 0, sum_err = 0;
    fprintf(output, "{\"task\":\"known_item_boolean_top5\",\"order\":\"%s\",\"k\":5,\"cases\":[",
            order);
    while (getline(&line, &capacity, queries) >= 0) {
        char *tab = strchr(line, '\t');
        if (!tab) {
            fprintf(stderr, "Invalid query row\n");
            return 1;
        }
        *tab = 0;
        char *query = tab + 1;
        query[strcspn(query, "\r\n")] = 0;
        rewind(relevance);
        char rel_id[64];
        unsigned target = 0, grade = 0;
        bool found = false;
        while (fscanf(relevance, "%63s\t%u\t%u", rel_id, &target, &grade) == 3)
            if (!strcmp(rel_id, line)) {
                found = true;
                break;
            }
        if (!found || grade != 3) {
            fprintf(stderr, "Expected one grade-3 target per query\n");
            return 1;
        }
        FILE *input = tmpfile(), *capture = tmpfile();
        if (!input || !capture)
            return 1;
        fprintf(input, "%s\n", query);
        rewind(input);
        fflush(NULL);
        int in = dup(0), out = dup(1);
        dup2(fileno(input), 0);
        dup2(fileno(capture), 1);
        clearerr(stdin);
        clearerr(stdout);
        char *args[] = {(char *)"search", argv[1],           (char *)"--json", (char *)"--limit",
                        (char *)"5",      (char *)"--order", (char *)order};
        int status = ir_search_main(7, args);
        fflush(stdout);
        dup2(in, 0);
        dup2(out, 1);
        close(in);
        close(out);
        clearerr(stdin);
        clearerr(stdout);
        if (status) {
            fprintf(stderr, "Query evaluation failed\n");
            return 1;
        }
        rewind(capture);
        char *answer = NULL;
        size_t answer_capacity = 0;
        if (getline(&answer, &answer_capacity, capture) < 0)
            return 1;
        char *ids = strstr(answer, "\"ids\":[");
        if (!ids)
            return 1;
        ids += 7;
        unsigned rank = 0, position = 0;
        while (*ids && *ids != ']') {
            char *end = NULL;
            unsigned long id = strtoul(ids, &end, 10);
            if (end == ids)
                return 1;
            ++position;
            if (id == target)
                rank = position;
            ids = end;
            if (*ids == ',')
                ++ids;
        }
        double p = rank ? 0.2 : 0, r = rank ? 1 : 0, ndcg = rank ? 1 / log2(rank + 1.) : 0,
               err = rank ? 0.875 / rank : 0;
        if (total)
            fputc(',', output);
        fprintf(output,
                "{\"id\":\"%s\",\"target\":%u,\"rank\":%u,\"p\":%.8f,\"recall\":%.8f,\"dcg\":%.8f,"
                "\"ndcg\":%.8f,\"err\":%.8f}",
                line, target, rank, p, r, 7 * ndcg, ndcg, err);
        ++total;
        sum_p += p;
        sum_r += r;
        sum_ndcg += ndcg;
        sum_err += err;
        free(answer);
        fclose(input);
        fclose(capture);
    }
    bool good = !ferror(queries) && total > 0;
    fprintf(output,
            "],\"query_count\":%u,\"avg_precision\":%.8f,\"avg_recall\":%.8f,\"avg_ndcg\":%.8f,"
            "\"avg_err\":%.8f}\n",
            total, total ? sum_p / total : 0, total ? sum_r / total : 0,
            total ? sum_ndcg / total : 0, total ? sum_err / total : 0);
    free(line);
    fclose(queries);
    fclose(relevance);
    if (fclose(output))
        good = false;
    return good ? 0 : 1;
}
