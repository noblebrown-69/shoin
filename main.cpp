#include <QByteArray>
#include <QApplication>
#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QFile>
#include <QTimer>
#include <cstdio>
#include "DocumentIo.h"
#include "ShoinFrame.h"

#ifndef SHOIN_VERSION
#define SHOIN_VERSION "2.1.4"
#endif

static int runHeadlessConvert(const QString &inPath, const QString &outPath)
{
    QString err;
    const QFileInfo inInfo(inPath);
    const QString html = DocumentIo::htmlFromFile(inPath, &err);
    bool ok = err.isEmpty();
    if (ok)
        ok = DocumentIo::writeFromHtml(outPath, html, &err);
    const QFileInfo outInfo(outPath);
    std::fprintf(stdout, "app: %s\n", qPrintable(QCoreApplication::applicationName()));
    std::fprintf(stdout, "version: %s\n", qPrintable(QCoreApplication::applicationVersion()));
    std::fprintf(stdout, "in: %s\n", qPrintable(inInfo.absoluteFilePath()));
    std::fprintf(stdout, "out: %s\n", qPrintable(QFileInfo(outPath).absoluteFilePath()));
    std::fprintf(stdout, "in_size: %lld\n", static_cast<long long>(inInfo.size()));
    std::fprintf(stdout, "out_size: %lld\n", static_cast<long long>(outInfo.size()));
    std::fprintf(stdout, "format: %s\n", qPrintable(DocumentIo::detectFormatName(inPath)));
    std::fprintf(stdout, "table_count: %lld\n", static_cast<long long>(html.toLower().count(QStringLiteral("<table"))));
    std::fprintf(stdout, "has_font_span: %s\n",
                 (html.contains(QLatin1String("font-family"), Qt::CaseInsensitive)
                  || html.contains(QLatin1String("font-size"), Qt::CaseInsensitive)) ? "yes" : "no");
    std::fprintf(stdout, "health: %s\n", (ok && outInfo.exists() && outInfo.size() > 0) ? "ok" : "fail");
    if (!ok && !err.isEmpty())
        std::fprintf(stderr, "error: %s\n", qPrintable(err));
    return (ok && outInfo.exists() && outInfo.size() > 0) ? 0 : 1;
}

static QString firstLeftoverExistingFile(const QStringList &args)
{
    for (int i = 1; i < args.size(); ++i) {
        const QString a = args.at(i);
        if (a == QLatin1String("--convert")) {
            i += 2;
            continue;
        }
        if (a == QLatin1String("--save-as")
            || a == QLatin1String("--print-to-file")) {
            i += 1;
            continue;
        }
        if (a == QLatin1String("--listen")
            || a == QLatin1String("--print-info")
            || a == QLatin1String("--print-lp"))
            continue;
        if (a.startsWith(QLatin1Char('-')))
            continue;
        const QFileInfo fi(a);
        if (fi.exists() && fi.isFile())
            return fi.absoluteFilePath();
    }
    return QString();
}


static void ensureSpellcheckDictionariesPath(int argc, char *argv[])
{
    if (!qEnvironmentVariableIsEmpty("QTWEBENGINE_DICTIONARIES_PATH"))
        return;

    const QByteArray appdir = qgetenv("APPDIR");
    if (!appdir.isEmpty()) {
        const QString p = QString::fromLocal8Bit(appdir)
            + QStringLiteral("/usr/share/qtwebengine_dictionaries");
        if (QDir(p).exists()) {
            qputenv("QTWEBENGINE_DICTIONARIES_PATH", QFile::encodeName(p));
            return;
        }
    }

    const QString homeLocal = QDir::homePath()
        + QStringLiteral("/.local/share/qtwebengine_dictionaries");
    if (QFileInfo::exists(homeLocal + QStringLiteral("/en-US.bdic"))) {
        qputenv("QTWEBENGINE_DICTIONARIES_PATH", QFile::encodeName(homeLocal));
        return;
    }

    if (argc > 0) {
        const QString beside = QFileInfo(QString::fromLocal8Bit(argv[0])).absolutePath()
            + QStringLiteral("/qtwebengine_dictionaries");
        if (QFileInfo::exists(beside + QStringLiteral("/en-US.bdic"))) {
            qputenv("QTWEBENGINE_DICTIONARIES_PATH", QFile::encodeName(beside));
            return;
        }
    }
}

// lite: low-RAM QtWebEngine defaults (Qt 6.4 / Chromium 102). Disable with
// --full or SHOIN_FULL=1 (or WEBENGINE_FULL=1). Flags already present are not duplicated.
static void applyLiteWebEngineFlags(int argc, char *argv[])
{
    for (int i = 1; i < argc; ++i)
        if (qstrcmp(argv[i], "--full") == 0)
            return;
    if (qEnvironmentVariableIntValue("SHOIN_FULL") || qEnvironmentVariableIntValue("WEBENGINE_FULL"))
        return;
    QByteArray flags = qgetenv("QTWEBENGINE_CHROMIUM_FLAGS");
    const char *lite[] = {
        "--renderer-process-limit=1",
        "--disable-background-networking",
        "--js-flags=--max-old-space-size=128",
    };
    for (const char *f : lite) {
        const QByteArray key = QByteArray(f).split('=').first();
        if (!flags.contains(key))
            flags += (flags.isEmpty() ? "" : " ") + QByteArray(f);
    }
    qputenv("QTWEBENGINE_CHROMIUM_FLAGS", flags);
}


#ifdef SHOIN_USE_KATSUJI
#include "MonasteryEditor.h"
#include "checklist.h"
#include <QKeyEvent>
#include <QElapsedTimer>
#include <QTemporaryDir>
#include <algorithm>

static int runKatsujiSelfTest(QApplication &app) {
    int passed = 0, failed = 0;
    auto chk = [&](bool cond, const char *name) {
        if (cond) { ++passed; std::fprintf(stdout, "  [PASS] %s\n", name); }
        else      { ++failed; std::fprintf(stdout, "  [FAIL] %s\n", name); }
    };

    std::fprintf(stdout, "=== Shoin %s (Katsuji backend) Self-Test ===\n", SHOIN_VERSION);
    MonasteryEditor ed;
    auto *ke = ed.katsujiEditor();
    chk(ke != nullptr, "MonasteryEditor creates KatsujiEditorWidget");

    const QString src = QStringLiteral(
        "<h1>Daily</h1>"
        "<ul class=\"checklist\">"
        "<li class=\"task\"><input type=\"checkbox\" contenteditable=\"false\" data-ledger-id=\"abc-1\" data-ledger-kind=\"todo\"><span>Task A</span></li>"
        "<li class=\"task done\"><input type=\"checkbox\" contenteditable=\"false\" checked=\"\" data-ledger-id=\"abc-2\" data-ledger-kind=\"recurring\"><span>Task B</span></li>"
        "</ul>");
    ed.setHtml(src);
    chk(!ed.isDirty() && ed.getWordCount() == 5, "setHtml loads cleanly without marking dirty and computes word count");

    bool changedClean = true;
    qint64 rev0 = -1;
    ed.fetchHtmlIfDirtySince(0, [&](bool ch, qint64 r, const QString &) { changedClean = ch; rev0 = r; });
    chk(!changedClean && rev0 == 0, "fetchHtmlIfDirtySince skips write when clean");

    ke->moveCursor(QTextCursor::End);
    QKeyEvent enterEv(QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier, QStringLiteral("\n"));
    QApplication::sendEvent(ke, &enterEv);
    ke->insertPlainText(QStringLiteral("Task C"));
    QKeyEvent tabEv(QEvent::KeyPress, Qt::Key_Tab, Qt::NoModifier, QStringLiteral("\t"));
    QApplication::sendEvent(ke, &tabEv);
    QKeyEvent ctrlEnter(QEvent::KeyPress, Qt::Key_Return, Qt::ControlModifier);
    QApplication::sendEvent(ke, &ctrlEnter);
    QApplication::sendEvent(ke, &enterEv);
    QApplication::sendEvent(ke, &enterEv);
    QApplication::sendEvent(ke, &enterEv);
    ke->insertPlainText(QStringLiteral("Notes"));
    chk(ed.isDirty(), "Typing marks editor dirty");

    const QString saved = ed.getHtml();
    chk(saved.contains(QStringLiteral("data-ledger-id=\"abc-1\"")) &&
        saved.contains(QStringLiteral("data-ledger-kind=\"recurring\"")) &&
        saved.contains(QStringLiteral("<ul class=\"checklist\">")) &&
        saved.contains(QStringLiteral("<p>Notes</p>")),
        "Saved semantic HTML preserves ledger attrs, nested checklists, and exited paragraph");

    int replCount = 0;
    ed.replaceAll(QStringLiteral("Task"), QStringLiteral("Item"), true, [&](int n) { replCount = n; });
    chk(replCount == 3 && ke->toPlainText().contains(QStringLiteral("Item A")), "replaceAll replaces all 3 occurrences");

    ed.execCommand(QStringLiteral("undo"));
    chk(ke->toPlainText().contains(QStringLiteral("Task A")), "Undo reverts replaceAll");

    ed.applyTheme(themeForId(ThemeId::Neon));
    QTemporaryDir td;
    const QString pdfPath = td.filePath(QStringLiteral("test.pdf"));
    bool pdfDone = false, pdfOk = false;
    QObject::connect(&ed, &MonasteryEditor::pdfPrintingFinished, [&](const QString &, bool ok) {
        pdfDone = true; pdfOk = ok;
    });
    ed.printToPdf(pdfPath, QPageLayout(QPageSize(QPageSize::Letter), QPageLayout::Portrait, QMarginsF(0.5,0.5,0.5,0.5), QPageLayout::Inch));
    app.processEvents();
    chk(pdfDone && pdfOk && QFileInfo(pdfPath).size() > 500, "printToPdf exports non-empty PDF and emits pdfPrintingFinished");


    // Undo across checklist toggle
    ed.setHtml(src);
    ke->toggleChecklistBlock(1, false);
    const bool toggledOn = katsuji::isChecklistDone(ke->document()->findBlockByNumber(1));
    ke->undo();
    const bool undoneOff = !katsuji::isChecklistDone(ke->document()->findBlockByNumber(1));
    chk(toggledOn && undoneOff, "Undo reverts checklist toggle cleanly");

    // 3 MB book stress test: measure typing latency
    {
        QString bigHtml;
        bigHtml.reserve(3200000);
        const QString para = QStringLiteral("<p>The quick brown fox jumps over the lazy dog in a quiet monastery garden beside the cedar hills and stone lanterns. </p>");
        while (bigHtml.size() < 3000000) bigHtml += para;
        QElapsedTimer loadT;
        loadT.start();
        ed.setHtml(bigHtml);
        const qint64 loadMs = loadT.elapsed();

        ke->moveCursor(QTextCursor::Start);
        QVector<double> keyMs;
        for (int i = 0; i < 20; ++i) {
            QElapsedTimer kt;
            kt.start();
            QKeyEvent ev(QEvent::KeyPress, Qt::Key_A, Qt::NoModifier, QStringLiteral("a"));
            QApplication::sendEvent(ke, &ev);
            keyMs.push_back(kt.nsecsElapsed() / 1e6);
        }
        std::sort(keyMs.begin(), keyMs.end());
        const double medMs = keyMs[keyMs.size() / 2];
        const double maxMs = keyMs.back();
        std::fprintf(stdout, "  [PERF] 3MB book: load=%lld ms, typing median=%.2f ms, max=%.2f ms, words=%d\n",
                     static_cast<long long>(loadMs), medMs, maxMs, ed.getWordCount());
        chk(medMs < 50.0, "3 MB book stress: median typing latency < 50 ms");
    }

    std::fprintf(stdout, "=== Shoin Katsuji Self-Test: %d passed, %d failed ===\n", passed, failed);
    return failed == 0 ? 0 : 1;
}
#endif

int main(int argc, char *argv[]) {
    // --version: print and exit before any GUI or display is touched.
    for (int i = 1; i < argc; ++i) {
        if (qstrcmp(argv[i], "--version") == 0) {
            std::fprintf(stdout, "Shoin %s\n", SHOIN_VERSION);
            return 0;
        }
    }
    // Headless --convert: no display, no WebEngine (same as Monastery 2.1.0).
    for (int i = 1; i < argc; ++i) {
        if (qstrcmp(argv[i], "--convert") == 0) {
            QCoreApplication capp(argc, argv);
            capp.setApplicationName("Shoin");
            capp.setApplicationVersion(QStringLiteral(SHOIN_VERSION));
            capp.setOrganizationName("Shoin");
            const QStringList cargs = capp.arguments();
            const int c = cargs.indexOf(QStringLiteral("--convert"));
            if (c + 2 >= cargs.size()) {
                std::fprintf(stderr, "usage: %s --convert <in> <out>\n", qPrintable(capp.applicationName()));
                return 1;
            }
            return runHeadlessConvert(cargs.at(c + 1), cargs.at(c + 2));
        }
    }
    applyLiteWebEngineFlags(argc, argv);
    ensureSpellcheckDictionariesPath(argc, argv);
    QApplication app(argc, argv);
    app.setApplicationName("Shoin");
    app.setApplicationVersion(QStringLiteral(SHOIN_VERSION));
    app.setOrganizationName("Shoin");

    const QStringList args = app.arguments();
#ifdef SHOIN_USE_KATSUJI
    if (args.contains(QStringLiteral("--self-test"))) return runKatsujiSelfTest(app);
#endif
    const int conv = args.indexOf(QStringLiteral("--convert"));
    if (conv >= 0) {
        if (conv + 2 >= args.size()) {
            std::fprintf(stderr, "usage: %s --convert <in> <out>\n", qPrintable(app.applicationName()));
            return 1;
        }
        return runHeadlessConvert(args.at(conv + 1), args.at(conv + 2));
    }

    ShoinFrame frame;
    const QString leftover = firstLeftoverExistingFile(args);
    if (!leftover.isEmpty())
        frame.openPath(leftover);
    frame.show();

    const bool listen = args.contains(QStringLiteral("--listen"))
        || args.contains(QStringLiteral("--save-as"))
        || args.contains(QStringLiteral("--print-info"))
        || args.contains(QStringLiteral("--print-to-file"))
        || args.contains(QStringLiteral("--print-lp"))
        || qEnvironmentVariableIntValue("SHOIN_LISTEN") != 0
        || !qEnvironmentVariable("SHOIN_SAVE_AS").isEmpty();
    if (listen) {
        QTimer::singleShot(20000, &app, []() {
            std::fprintf(stdout, "health: timeout\n");
            std::fflush(stdout);
            QCoreApplication::quit();
        });
    }

    return app.exec();
}
