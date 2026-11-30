// Runs every Qt Test class in one binary; each subject keeps its own file.

#include <QGuiApplication>

int runLayoutTests(int argc, char *argv[]);
int runLuaConfigTests(int argc, char *argv[]);
int runHyprlandTests(int argc, char *argv[]);
int runConfigFileTests(int argc, char *argv[]);
int runBackendTests(int argc, char *argv[]);
int runThemeTests(int argc, char *argv[]);

int main(int argc, char *argv[]) {
    QGuiApplication app(argc, argv);
    int failed = 0;
    failed += runLayoutTests(argc, argv);
    failed += runLuaConfigTests(argc, argv);
    failed += runHyprlandTests(argc, argv);
    failed += runConfigFileTests(argc, argv);
    failed += runBackendTests(argc, argv);
    failed += runThemeTests(argc, argv);
    return failed == 0 ? 0 : 1;
}
