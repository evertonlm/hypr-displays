// Runs every Qt Test class in one binary; each subject keeps its own file.

#include <QGuiApplication>

int runThemeTests(int argc, char *argv[]);

int main(int argc, char *argv[]) {
    QGuiApplication app(argc, argv);
    int failed = 0;
    failed += runThemeTests(argc, argv);
    return failed == 0 ? 0 : 1;
}
