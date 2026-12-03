const action = process.env.IR_MONGO_ACTION;
const lab = process.env.IR_MONGO_LAB || '';
const projection = { text_gzip: 0, raw_gzip: 0 };

function show(command, run) {
    print('\n  $ ' + command);
    const result = run();
    if (Array.isArray(result) && result.length === 0) print('Совпадений нет.');
    else printjson(result);
}

function limitValue() {
    const value = Number(process.env.IR_MONGO_LIMIT || '3');
    if (!Number.isInteger(value) || value < 1 || value > 50)
        throw Error('Количество записей должно быть от 1 до 50.');
    return value;
}

function articleId(value) {
    if (!/^[0-9]+$/.test(value) || Number(value) > 4294967295)
        throw Error('ID статьи должен быть целым числом от 0 до 4294967295.');
    return Number(value);
}

function find(collection, filter, limit) {
    const command = 'db.' + collection + '.find(' + EJSON.stringify(filter) +
        ', {text_gzip:0, raw_gzip:0}).sort({_id:1}).limit(' + limit + ')';
    show(command, () => db.getCollection(collection).find(filter, projection)
        .sort({ _id: 1 }).limit(limit).toArray());
}

function summary() {
    show('db.getName()', () => db.getName());
    show('show collections', () => db.getCollectionNames());
    show('db.articles.countDocuments()', () => db.articles.countDocuments());
    show('db.raw_documents.countDocuments()', () => db.raw_documents.countDocuments());
    show('db.raw_queue.countDocuments({state:{$ne:"done"}})',
        () => db.raw_queue.countDocuments({ state: { $ne: 'done' } }));
}

function contains(text) {
    return { $regex: text.replace(/[.*+?^${}()|[\]\\]/g, '\\$&'), $options: 'i' };
}

if (action === 'default') {
    summary();
    find('articles', {}, 3);
    if (lab === '2') {
        find('raw_documents', {}, 2);
        find('raw_queue', { state: { $ne: 'done' } }, 3);
    }
} else if (action === 'summary') {
    summary();
} else if (action === 'article') {
    find('articles', { _id: articleId(process.env.IR_MONGO_VALUE || '0') }, 1);
} else if (action === 'search') {
    find('articles', { title: contains(process.env.IR_MONGO_VALUE || 'dark matter') }, limitValue());
} else if (action === 'raw') {
    find('raw_documents', {}, limitValue());
} else if (action === 'queue') {
    find('raw_queue', { state: { $ne: 'done' } }, limitValue());
} else if (action === 'custom') {
    const collection = process.env.IR_MONGO_COLLECTION;
    const field = process.env.IR_MONGO_FIELD;
    const value = process.env.IR_MONGO_VALUE || '';
    const allowed = {
        articles: ['_id', 'title', 'journal', 'record_id', 'url'],
        raw_documents: ['url', 'source', 'record_id'],
        raw_queue: ['url', 'state']
    };
    if (!allowed[collection] || !allowed[collection].includes(field))
        throw Error('Выберите поле указанной коллекции.');
    if (!value) throw Error('Значение фильтра не должно быть пустым.');
    const filter = {};
    filter[field] = collection === 'articles' && field === '_id' ? articleId(value)
        : field === 'state' || field === 'record_id' ? value : contains(value);
    find(collection, filter, limitValue());
} else {
    throw Error('Неизвестный запрос MongoDB.');
}
