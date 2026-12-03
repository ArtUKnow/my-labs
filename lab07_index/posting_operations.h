#ifndef IR_POSTING_OPERATIONS_H
#define IR_POSTING_OPERATIONS_H
enum Kind { TERM, AND, OR, NOT, LEFT, RIGHT, END };
inline Array<uint32_t> *combine(Array<uint32_t> *a, Array<uint32_t> *b, Kind operation) {
    Array<uint32_t> *result = new Array<uint32_t>;
    size_t i = 0, j = 0;
    while (i < a->length && j < b->length) {
        uint32_t x = a->items[i], y = b->items[j];
        if (x == y) {
            if (operation != NOT)
                result->add(x);
            ++i;
            ++j;
        } else if (x < y) {
            if (operation == OR || operation == NOT)
                result->add(x);
            ++i;
        } else {
            if (operation == OR)
                result->add(y);
            ++j;
        }
    }
    if (operation == OR || operation == NOT)
        while (i < a->length)
            result->add(a->items[i++]);
    if (operation == OR)
        while (j < b->length)
            result->add(b->items[j++]);
    delete a;
    delete b;
    return result;
}
#endif
