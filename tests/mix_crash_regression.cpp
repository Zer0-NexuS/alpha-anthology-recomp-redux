// One content-verified producer for the cold title, extended attract and every
// maintained stage pose. The focused callback regression runs separately.
#define main mixAttractMain
#include "mix_attract_replay.cpp"
#undef main
#define main mixStagesMain
#include "mix_stages_qa.cpp"
#undef main

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    std::filesystem::path root(argv[2]);
    std::string attract = (root / "attract").string();
    std::string stages = (root / "stages").string();
    char *attractArgs[]{argv[0], argv[1], attract.data(), argv[0]};
    if (const int result = mixAttractMain(4, attractArgs)) return result;
    char *stageArgs[]{argv[0], argv[1], stages.data()};
    if (const int result = mixStagesMain(3, stageArgs)) return result;
    std::cout << "MIX_CRASH_REGRESSION_PASS cold_fields=12000 stages=28 captures=150\n";
    return 0;
}
