#ifndef MONASTERYEDITOR_H
#define MONASTERYEDITOR_H

#include <QPageLayout>
#include <QTimer>
#include <QWidget>
#include <functional>
#include "Theme.h"

#ifdef SHOIN_USE_KATSUJI
#include "katsuji_editor_widget.h"
#include "spell_checker.h"
#else
#include <QWebEngineView>
#include <QWebEnginePage>
#endif

class QMenu;

class MonasteryEditor : public QWidget {
    Q_OBJECT
public:
    explicit MonasteryEditor(QWidget *parent = nullptr);
    void execCommand(const QString &cmd, const QString &value = QString());
    void insertChecklist();
    void insertTable(int rows, int cols, bool withHeader);
    void tableOperation(const QString &op, const std::function<void(bool ok)> &callback = nullptr);
    QString getHtml();
    void setHtml(const QString &html);
    int getWordCount();
    void refreshHighlighter();

#ifdef SHOIN_USE_KATSUJI
    katsuji::KatsujiEditorWidget* katsujiEditor() const { return m_editor; }
#else
    QWebEngineView* webView() const { return m_webView; }
#endif
    void setMoveCheckedToBottom(bool enabled);
    void printToPdf(const QString &filePath, const QPageLayout &layout);
    QMenu* createEditorContextMenu();

    void fetchHtml(const std::function<void(const QString &)> &callback);
    void fetchHtmlIfDirtySince(qint64 lastSavedRev,
                               const std::function<void(bool changed, qint64 rev, const QString &html)> &callback);
    void requestWordCount(const std::function<void(int)> &callback);
    bool queryDirtyNow();
    void markClean();
    void markDirty();
    bool isDirty() const { return m_dirty; }
    QString lastGoodHtml() const { return m_cachedHtml; }
    static bool htmlIsEmpty(const QString &html);
    void applyFontSize(int pointSize);
    void applyFontFamily(const QString &name);
    void applyBlockStyle(const QString &tag, const std::function<void(bool applied)> &callback = nullptr);
    void applyTheme(const Theme &theme);
    void findText(const QString &needle, bool backward, bool matchCase,
                  const std::function<void(bool found, int index, int total)> &callback);
    void replaceCurrent(const QString &needle, const QString &replacement, bool matchCase,
                        const std::function<void(int replaced, int remaining, int index)> &callback);
    void replaceAll(const QString &needle, const QString &replacement, bool matchCase,
                    const std::function<void(int replaced)> &callback);
    void requestHeadingFont(const std::function<void(const QString &family, int pt,
                                                     const QString &caretFamily, int caretPt,
                                                     bool found)> &callback);

signals:
    void wordCountChanged(int count);
    void dirtyChanged(bool dirty);
    void ready(bool ok);
    void selectionFontChanged(const QString &family, int pt);
    void selectionStyleChanged(const QString &blockTag);
    void pdfPrintingFinished(const QString &filePath, bool success);
    void ledgerCheckRequested(const QString &id); /* FORK:shoin-ledger */

private:
#ifdef SHOIN_USE_KATSUJI
    void scheduleSpellcheck();
    void runSpellcheck();
    void updateSelectionSignals();
    int computeWordCount() const;
    QString currentBlockTag() const;

    katsuji::KatsujiEditorWidget *m_editor = nullptr;
    katsuji::SpellChecker m_spellChecker;
    QTimer *m_spellTimer = nullptr;
    QTimer *m_wordCountTimer = nullptr;
    bool m_loading = false;
    qint64 m_rev = 0;
    int m_cachedWordCount = 0;
    QString m_cachedHtml;
    QString m_cachedSelFamily;
    int m_cachedSelPt = 0;
    QString m_cachedSelBlock;
    Theme m_currentTheme;
    bool m_dirty = false;
#else
    void considerHtmlCache(const QString &html);
    void pollEditorState();
    void pollSelectionFont();
    void handleFontProbeResult(const QVariant &result);

    QWebEngineView *m_webView;
    QTimer *m_pollTimer;
    int m_cachedWordCount = 0;
    QString m_cachedHtml;
    QString m_cachedSelFamily;
    int m_cachedSelPt = 0;
    QString m_cachedSelBlock;
    bool m_isLoaded = false;
    QString m_pendingHtml;
    bool m_hasPendingHtml = false;
    int m_setHtmlAttempts = 0;
    Theme m_pendingTheme;
    bool m_hasPendingTheme = false;
    qint64 m_lastHtmlPullMs = 0;
    qint64 m_lastPulledHtmlRev = -1;
    void applyPendingHtml();
    void applyThemeNow(const Theme &theme);
    bool m_dirty = false;
#endif
};

#endif // MONASTERYEDITOR_H
