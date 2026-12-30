static bool counts(uint64_t n, const char *want) {
    char text[VV_COUNT_TEXT];
    return !strcmp(vv_count_text(text, n), want);
}

static bool costs(double dollars, const char *want) {
    char text[VV_COST_TEXT];
    return !strcmp(vivid_cost_text(text, dollars), want);
}

static void usage(void) {
    CHECK(counts(0, "0") && counts(999, "999") && counts(1000, "1.0k") &&
        counts(9949, "9.9k") && counts(12500, "13k"));
    CHECK(counts(9950, "10k") && counts(200000, "200k") && counts(999499, "999k") && counts(999500, "1.0M") &&
        counts(1500000, "1.5M"));
    CHECK(counts(12500000, "12.5M") && counts(999960000, "1.0B") && counts(UINT64_MAX, "18446744073.7B"));

    CHECK(costs(0, "$0.00") && costs(-1, "$0.00") && costs((double)NAN, "$0.00") &&
        costs((double)INFINITY, "$0.00"));
    CHECK(costs(0.00042, "$0.0004") && costs(0.125, "$0.125") && costs(12.3456, "$12.35"));
    CHECK(costs(0.0000001, "<$0.0001") && costs(0.9999, "$1.00") && costs(1e300, "$1000000000000000.00"));

    const VividPricing price = {3, 15, 0.3};
    CHECK(vivid_usage_cost((VividUsage){1000000, 0, 0}, price) == 3 &&
        vivid_usage_cost((VividUsage){0, 1000000, 0}, price) == 15);
    CHECK(fabs(vivid_usage_cost((VividUsage){0, 0, 2000000}, price) - 0.6) < 1e-9);
    const VividUsage huge = {UINT64_MAX, UINT64_MAX, UINT64_MAX},
        sum = vivid_usage_add((VividUsage){1, 2, 5}, (VividUsage){3, 4, 6});
    CHECK(vivid_usage_total(huge) == UINT64_MAX && vivid_usage_add(huge, huge).input == UINT64_MAX);
    CHECK(sum.input == 4 && sum.output == 6 && sum.cached == 11 && vivid_usage_total(sum) == 21);

    CHECK(vivid_tokenmeter_fraction(10, 0) == 0 && vivid_tokenmeter_fraction(0, 100) == 0 &&
        vivid_tokenmeter_fraction(300, 100) == 1);
    CHECK(vivid_tokenmeter_fraction(50, 100) == 0.5f &&
        vivid_tokenmeter_fraction(UINT64_MAX, UINT64_MAX) == 1);
    CHECK(vivid_tokenmeter_fraction(1, UINT64_MAX) < 0.001f);

    CHECK(vivid_modelsettings_tokens(0, 100) == 1 && vivid_modelsettings_tokens((double)NAN, 100) == 1 &&
        vivid_modelsettings_tokens(-5, 100) == 1);
    CHECK(vivid_modelsettings_tokens(1e30, 100) == 100 && vivid_modelsettings_tokens(9.6, 100) == 10 &&
        vivid_modelsettings_tokens(9999, 0) == 4096);
    CHECK(vivid_modelsettings_tokens(1e30, UINT64_MAX) == UINT64_MAX);
}

static uint64_t used;
static bool bare;
static void meter_scene(Vivid *ui, VividId parent) {
    TokenMeter("Context", .key = "meter", .used = used, .limit = 200000, .no_bar = bare);
    Cost("Session", .key = "cost", .usage = {12500, 900, 40000}, .pricing = {3, 15, 0.3}, .breakdown = !bare);
}

static void meters(Vivid *ui) {
    used = 31000;
    bare = false;
    stage(ui, meter_scene);
    CHECK(has(ui, "31k / 200k") && has(ui, "\"progress\"") && has(ui, "Context"));
    CHECK(has(ui, "$0.063") && has(ui, "In 13k") && has(ui, "Out 900") && has(ui, "Cached 40k"));
    const float tall = of(ui, vivid_key("meter")).h;
    bare = true;
    frame(ui);
    CHECK(of(ui, vivid_key("meter")).h < tall && !has(ui, "\"progress\"") && !has(ui, "Cached"));
    CHECK(idle(ui));
}
