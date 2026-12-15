/* Resource selection uses the same sources as the client build. */
static const wchar_t *fl_test_reject;
static int fl_file_checks,fl_file_malformed;
static int fl_test_members(const wchar_t *path,unsigned members) {
    fl_file_checks++;
    if(wcsstr(path,L"R:\\trial\\data\\")!=path || wcschr(path,L'/') || !members || members>FL_SHADERS) fl_file_malformed++;
    return !fl_test_reject || !wcsstr(path,fl_test_reject);
}
static void test_batch_files(void) {
    const wchar_t *exe=L"R:\\trial\\bin64\\dontstarve_steam_x64.exe";
    fl_file_checks=fl_file_malformed=0;
    fl_test_reject=NULL;
    CHECK(fl_asset_choice(NULL,fl_test_members)==0,"missing path");
    CHECK(fl_asset_choice(exe,NULL)==0,"missing member function");
    CHECK(!fl_asset_choice(L"client.exe",fl_test_members),"no parent directory");
    CHECK(fl_file_checks==0,"missing paths skip all checks");
    CHECK(fl_asset_choice(exe,fl_test_members)==2047 && fl_file_checks==23 && !fl_file_malformed,"manifest paths");
    CHECK(fl_asset_choice(L"R:\\trial\\other\\renamed.exe",fl_test_members)==2047,"no filename gate");
    fl_test_reject=L"anim\\spider_warrior_build.zip";
    CHECK(fl_asset_choice(exe,fl_test_members)==2045,"one bad build");
    fl_test_reject=L"anim\\ds_spider_basic.zip";
    CHECK(fl_asset_choice(exe,fl_test_members)==2044,"shared animation");
    fl_test_reject=L"anim\\bee.zip";
    CHECK(fl_asset_choice(exe,fl_test_members)==2035,"shared bee animation");
    fl_test_reject=L"anim\\ds_pig_basic.zip";
    CHECK(fl_asset_choice(exe,fl_test_members)==1023,"highest mask bit");
    fl_test_reject=L"databundles\\shaders.zip";
    CHECK(!fl_asset_choice(exe,fl_test_members),"shader mismatch");
    fl_test_reject=L"databundles\\scripts.zip";
    CHECK(fl_asset_choice(exe,fl_test_members)==2047,"scripts.zip is not an animation dependency");
    fl_test_reject=NULL;
    CHECK(!fl_file_malformed,"relative paths normalized");
}
