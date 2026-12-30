#include "../scan.h"

static const char *const keywords[] = {
    "add", "all", "alter", "analyze", "and", "any", "as", "asc", "begin", "between", "by",
    "cascade", "case", "cast", "check", "collate", "column", "commit", "constraint", "create",
    "cross", "current", "default", "delete", "desc", "distinct", "do", "drop", "else", "end",
    "except", "exists", "explain", "false", "fetch", "filter", "for", "foreign", "from", "full",
    "function", "grant", "group", "having", "if", "ilike", "in", "index", "inner", "insert",
    "intersect", "into", "is", "join", "key", "language", "lateral", "left", "like", "limit",
    "materialized", "natural", "not", "null", "nulls", "offset", "on", "only", "or", "order",
    "outer", "over", "partition", "primary", "procedure", "recursive", "references", "rename",
    "replace", "restrict", "returning", "returns", "revoke", "right", "rollback", "row", "rows",
    "schema", "select", "sequence", "set", "table", "temporary", "then", "to", "transaction",
    "trigger", "true", "truncate", "union", "unique", "update", "using", "values", "view", "when",
    "where", "window", "with"
};
static const char *const types[] = {
    "bigint", "bigserial", "blob", "bool", "boolean", "bytea", "char", "character", "date",
    "datetime", "decimal", "double", "float", "inet", "int", "integer", "interval", "json", "jsonb",
    "numeric", "precision", "real", "serial", "smallint", "text", "time", "timestamp",
    "timestamptz", "tinyint", "uuid", "varchar", "varying", "xml"
};
const VvWords vv_words_sql = {
    keywords, types, sizeof(keywords) / sizeof(*keywords), sizeof(types) / sizeof(*types),
    "--", VV_BLOCKS | VV_ANY_CASE | VV_SINGLE | VV_DOUBLED
};
