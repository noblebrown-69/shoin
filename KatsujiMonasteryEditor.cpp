#include "MonasteryEditor.h"

#include "checklist.h"
#include "doc_io.h"
#include "page_layout.h"
#include "semantic_html.h"
#include "table_ops.h"

#include <QAction>
#include <QColor>
#include <QContextMenuEvent>
#include <QDir>
#include <QFont>
#include <QStandardPaths>
#include <QMenu>
#include <QRegularExpression>
#include <QTextBlock>
#include <QTextCharFormat>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextList>
#include <QTextTable>
#include <QVBoxLayout>
#include <cmath>

namespace {

QString firstFontFamily(const QString &cssFamily) {
    QString f = cssFamily.split(QLatin1Char(',')).value(0).trimmed();
    f.remove(QLatin1Char('\''));
    f.remove(QLatin1Char('"'));
    if (f.isEmpty()) f = QStringLiteral("Georgia");
    return f;
}

} // namespace

MonasteryEditor::MonasteryEditor(QWidget *parent) : QWidget(parent) {
    auto *lay = new QVBoxLayout(this);
    lay->setContentsMargins(0, 0, 0, 0);
    lay->setSpacing(0);

    m_editor = new katsuji::KatsujiEditorWidget(this);
    m_editor->setFrameShape(QFrame::NoFrame);
    m_editor->setContextMenuPolicy(Qt::CustomContextMenu);
    m_editor->setTabStopDistance(40.0);
    m_editor->setLedgerSyncEnabled(true); /* FORK:shoin-ledger */
    connect(m_editor, &katsuji::KatsujiEditorWidget::ledgerCheckRequested,
            this, &MonasteryEditor::ledgerCheckRequested); /* FORK:shoin-ledger */
    lay->addWidget(m_editor, 1);

    const QString userDict = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/user_dict.txt");
    QDir().mkpath(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation));
    m_spellChecker.initialize(userDict);

    m_spellTimer = new QTimer(this);
    m_spellTimer->setSingleShot(true);
    m_spellTimer->setInterval(300);
    connect(m_spellTimer, &QTimer::timeout, this, &MonasteryEditor::runSpellcheck);

    m_wordCountTimer = new QTimer(this);
    m_wordCountTimer->setSingleShot(true);
    m_wordCountTimer->setInterval(400);
    connect(m_wordCountTimer, &QTimer::timeout, this, [this]() {
        const int wc = computeWordCount();
        if (wc != m_cachedWordCount) {
            m_cachedWordCount = wc;
            emit wordCountChanged(wc);
        }
    });

    connect(m_editor, &QWidget::customContextMenuRequested, this, [this](const QPoint &pos) {
        QMenu *menu = createEditorContextMenu();
        if (menu) {
            menu->exec(m_editor->mapToGlobal(pos));
            delete menu;
        }
    });

    connect(m_editor, &QTextEdit::textChanged, this, [this]() {
        if (m_loading) return;
        ++m_rev;
        if (!m_dirty) {
            m_dirty = true;
            emit dirtyChanged(true);
        }
        if (m_wordCountTimer) m_wordCountTimer->start();
        scheduleSpellcheck();
    });

    connect(m_editor, &QTextEdit::cursorPositionChanged, this, &MonasteryEditor::updateSelectionSignals);

    applyTheme(themeForId(ThemeId::Leather));

    QTimer::singleShot(0, this, [this]() {
        emit ready(true);
    });
}

int MonasteryEditor::computeWordCount() const {
    if (!m_editor || !m_editor->document()) return 0;
    int count = 0;
    for (QTextBlock b = m_editor->document()->begin(); b.isValid(); b = b.next()) {
        const QString t = b.text();
        bool inWord = false;
        for (const QChar ch : t) {
            if (ch.isSpace()) {
                inWord = false;
            } else if (!inWord) {
                inWord = true;
                ++count;
            }
        }
    }
    return count;
}

QString MonasteryEditor::currentBlockTag() const {
    if (!m_editor) return QStringLiteral("p");
    const QTextBlock b = m_editor->textCursor().block();
    const QTextBlockFormat bf = b.blockFormat();
    const int hl = bf.headingLevel();
    if (hl == 1) return QStringLiteral("h1");
    if (hl == 2) return QStringLiteral("h2");
    if (hl == 3) return QStringLiteral("h3");
    if (bf.property(katsuji::PropBlockquote).toBool()) return QStringLiteral("blockquote");
    if (bf.property(katsuji::PropCodeBlock).toBool()) return QStringLiteral("pre");
    return QStringLiteral("p");
}

void MonasteryEditor::updateSelectionSignals() {
    if (!m_editor) return;
    const QTextCharFormat cf = m_editor->textCursor().charFormat();
    QFont f = cf.font();
    QString fam = f.family();
    if (fam.isEmpty()) fam = m_editor->document()->defaultFont().family();
    int pt = static_cast<int>(std::round(f.pointSizeF() > 0.0 ? f.pointSizeF() : 12.0));
    if (fam != m_cachedSelFamily || pt != m_cachedSelPt) {
        m_cachedSelFamily = fam;
        m_cachedSelPt = pt;
        emit selectionFontChanged(fam, pt);
    }
    const QString blk = currentBlockTag();
    if (blk != m_cachedSelBlock) {
        m_cachedSelBlock = blk;
        emit selectionStyleChanged(blk);
    }
}

void MonasteryEditor::scheduleSpellcheck() {
    if (m_spellTimer) m_spellTimer->start();
}

void MonasteryEditor::runSpellcheck() {
    if (!m_editor || !m_spellChecker.isReady()) return;
    QList<QTextEdit::ExtraSelection> extras;
    QTextCharFormat misFmt;
    misFmt.setUnderlineStyle(QTextCharFormat::WaveUnderline);
    misFmt.setUnderlineColor(QColor(QStringLiteral("#e05252")));

    static const QRegularExpression wordRe(QStringLiteral("[A-Za-z][A-Za-z'\\x{2019}-]{1,}"));
    QTextDocument *doc = m_editor->document();
    const int curBlockNum = m_editor->textCursor().blockNumber();
    QTextBlock startB = m_editor->cursorForPosition(QPoint(0, 0)).block();
    if (!startB.isValid()) startB = doc->begin();
    const int vpH = m_editor->viewport() ? m_editor->viewport()->height() : 800;
    QTextBlock endB = m_editor->cursorForPosition(QPoint(0, qMax(1, vpH))).block().next();
    int checked = 0;
    for (QTextBlock b = startB; b.isValid() && b != endB && checked < 120; b = b.next()) {
        if (b.blockFormat().property(katsuji::PropCodeBlock).toBool()) continue;
        const QString txt = b.text();
        auto it = wordRe.globalMatch(txt);
        while (it.hasNext()) {
            const auto m = it.next();
            const QString w = m.captured(0);
            if (b.blockNumber() == curBlockNum) {
                const int rel = m_editor->textCursor().positionInBlock();
                if (rel >= m.capturedStart(0) && rel <= m.capturedEnd(0)) continue;
            }
            if (!m_spellChecker.checkWord(w)) {
                QTextEdit::ExtraSelection sel;
                QTextCursor wc(b);
                wc.setPosition(b.position() + m.capturedStart(0));
                wc.setPosition(b.position() + m.capturedEnd(0), QTextCursor::KeepAnchor);
                sel.cursor = wc;
                sel.format = misFmt;
                extras.push_back(sel);
            }
        }
        ++checked;
    }
    m_editor->setExtraSelections(extras);
}

void MonasteryEditor::refreshHighlighter() {
    runSpellcheck();
}

void MonasteryEditor::execCommand(const QString &cmd, const QString &value) {
    if (!m_editor) return;
    const QString c = cmd.toLower();
    QTextCursor cur = m_editor->textCursor();

    if (c == QLatin1String("bold")) {
        QTextCharFormat cf;
        cf.setFontWeight(cur.charFormat().fontWeight() >= QFont::Bold ? QFont::Normal : QFont::Bold);
        m_editor->mergeCurrentCharFormat(cf);
    } else if (c == QLatin1String("italic")) {
        QTextCharFormat cf;
        cf.setFontItalic(!cur.charFormat().fontItalic());
        m_editor->mergeCurrentCharFormat(cf);
    } else if (c == QLatin1String("underline")) {
        QTextCharFormat cf;
        cf.setFontUnderline(!cur.charFormat().fontUnderline());
        m_editor->mergeCurrentCharFormat(cf);
    } else if (c == QLatin1String("strikethrough")) {
        QTextCharFormat cf;
        cf.setFontStrikeOut(!cur.charFormat().fontStrikeOut());
        m_editor->mergeCurrentCharFormat(cf);
    } else if (c == QLatin1String("justifyleft")) {
        m_editor->setAlignment(Qt::AlignLeft);
    } else if (c == QLatin1String("justifycenter")) {
        m_editor->setAlignment(Qt::AlignHCenter);
    } else if (c == QLatin1String("justifyright")) {
        m_editor->setAlignment(Qt::AlignRight);
    } else if (c == QLatin1String("justifyfull")) {
        m_editor->setAlignment(Qt::AlignJustify);
    } else if (c == QLatin1String("undo")) {
        m_editor->undo();
    } else if (c == QLatin1String("redo")) {
        m_editor->redo();
    } else if (c == QLatin1String("insertunorderedlist") || c == QLatin1String("insertorderedlist")) {
        const auto targetStyle = (c == QLatin1String("insertorderedlist"))
            ? QTextListFormat::ListDecimal : QTextListFormat::ListDisc;
        cur.beginEditBlock();
        if (katsuji::isChecklistBlock(cur.block())) {
            cur.setBlockFormat(katsuji::clearChecklistBlockFormat(cur.blockFormat()));
        }
        if (QTextList *list = cur.currentList()) {
            if (list->format().style() == targetStyle) {
                list->remove(cur.block());
                QTextBlockFormat bf = cur.blockFormat();
                bf.setIndent(0);
                cur.setBlockFormat(bf);
            } else {
                QTextListFormat lf = list->format();
                lf.setStyle(targetStyle);
                list->setFormat(lf);
            }
        } else {
            QTextListFormat lf;
            lf.setStyle(targetStyle);
            lf.setIndent(1);
            cur.createList(lf);
        }
        cur.endEditBlock();
    } else if (c == QLatin1String("indent")) {
        QTextBlockFormat bf = cur.blockFormat();
        bf.setLeftMargin(bf.leftMargin() + 24.0);
        cur.setBlockFormat(bf);
    } else if (c == QLatin1String("outdent")) {
        QTextBlockFormat bf = cur.blockFormat();
        bf.setLeftMargin(qMax(0.0, bf.leftMargin() - 24.0));
        cur.setBlockFormat(bf);
    } else if (c == QLatin1String("removeformat")) {
        QTextCharFormat clean;
        clean.setFont(m_editor->document()->defaultFont());
        m_editor->setCurrentCharFormat(clean);
        if (cur.hasSelection()) cur.setCharFormat(clean);
    } else if (c == QLatin1String("inserthorizontalrule")) {
        cur.beginEditBlock();
        QTextBlockFormat hrBf;
        hrBf.setProperty(katsuji::PropHr, true);
        hrBf.setTopMargin(10.0);
        hrBf.setBottomMargin(10.0);
        cur.insertBlock(hrBf);
        cur.insertBlock(QTextBlockFormat{});
        cur.endEditBlock();
    } else if (c == QLatin1String("createlink") && !value.isEmpty()) {
        QTextCharFormat cf = cur.charFormat();
        cf.setAnchor(true);
        cf.setAnchorHref(value);
        cf.setFontUnderline(true);
        if (cur.hasSelection()) {
            cur.mergeCharFormat(cf);
        } else {
            cur.insertText(value, cf);
        }
    }
    m_editor->setFocus();
}

void MonasteryEditor::insertChecklist() {
    if (m_editor) {
        m_editor->toggleChecklist();
        m_editor->setFocus();
    }
}

void MonasteryEditor::setMoveCheckedToBottom(bool enabled) {
    if (m_editor) m_editor->setMoveCheckedToBottom(enabled);
}

void MonasteryEditor::insertTable(int rows, int cols, bool withHeader) {
    if (!m_editor) return;
    QTextCursor cur = m_editor->textCursor();
    katsuji::TableSpec spec;
    spec.rows = qMax(1, rows);
    spec.cols = qMax(1, cols);
    spec.headerShading = withHeader;
    QTextTable *tbl = katsuji::table_ops::insertTable(cur, spec);
    if (tbl && withHeader) {
        for (int c = 0; c < tbl->columns(); ++c) {
            QTextCursor cc = tbl->cellAt(0, c).firstCursorPosition();
            QTextCharFormat hcf;
            hcf.setFontWeight(QFont::Bold);
            cc.mergeCharFormat(hcf);
        }
    }
    m_editor->setFocus();
}

void MonasteryEditor::tableOperation(const QString &op, const std::function<void(bool ok)> &callback) {
    bool ok = false;
    if (m_editor) {
        QTextCursor cur = m_editor->textCursor();
        const QString o = op.toLower();
        if (o == QLatin1String("addrowbelow") || o == QLatin1String("addrow")) {
            ok = katsuji::table_ops::addRowBelow(cur);
        } else if (o == QLatin1String("addcolright") || o == QLatin1String("addcolumnright") || o == QLatin1String("addcol")) {
            ok = katsuji::table_ops::addColumnRight(cur);
        } else if (o == QLatin1String("deleterow")) {
            ok = katsuji::table_ops::deleteCurrentRow(cur);
        } else if (o == QLatin1String("deletecol") || o == QLatin1String("deletecolumn")) {
            ok = katsuji::table_ops::deleteCurrentColumn(cur);
        } else if (o == QLatin1String("mergecells")) {
            ok = katsuji::table_ops::mergeSelectedCells(cur);
        } else if (o == QLatin1String("deletetable")) {
            if (QTextTable *tbl = cur.currentTable()) {
                QTextCursor tc(m_editor->document());
                tc.setPosition(tbl->firstPosition() - 1);
                tc.setPosition(tbl->lastPosition() + 1, QTextCursor::KeepAnchor);
                tc.removeSelectedText();
                ok = true;
            }
        }
    }
    if (callback) callback(ok);
}

QString MonasteryEditor::getHtml() {
    if (!m_editor) return m_cachedHtml;
    m_cachedHtml = m_editor->semanticHtml();
    return m_cachedHtml;
}

void MonasteryEditor::setHtml(const QString &html) {
    if (!m_editor) return;
    m_loading = true;
    m_editor->setSemanticHtml(html);
    m_cachedHtml = m_editor->semanticHtml();
    m_dirty = false;
    m_editor->document()->setModified(false);
    m_loading = false;

    m_cachedWordCount = computeWordCount();
    emit wordCountChanged(m_cachedWordCount);
    emit dirtyChanged(false);
    updateSelectionSignals();
    scheduleSpellcheck();
}

int MonasteryEditor::getWordCount() {
    m_cachedWordCount = computeWordCount();
    return m_cachedWordCount;
}

void MonasteryEditor::fetchHtml(const std::function<void(const QString &)> &callback) {
    const QString html = getHtml();
    if (callback) callback(html);
}

void MonasteryEditor::fetchHtmlIfDirtySince(
    qint64 lastSavedRev,
    const std::function<void(bool changed, qint64 rev, const QString &html)> &callback) {
    if (!callback) return;
    if (m_rev == lastSavedRev && !m_dirty) {
        callback(false, m_rev, QString());
        return;
    }
    const QString html = getHtml();
    callback(true, m_rev, html);
}

void MonasteryEditor::requestWordCount(const std::function<void(int)> &callback) {
    const int wc = getWordCount();
    if (callback) callback(wc);
}

bool MonasteryEditor::queryDirtyNow() {
    return m_dirty;
}

void MonasteryEditor::markClean() {
    m_dirty = false;
    if (m_editor && m_editor->document()) {
        m_editor->document()->setModified(false);
    }
    emit dirtyChanged(false);
}

void MonasteryEditor::markDirty() {
    ++m_rev;
    if (!m_dirty) {
        m_dirty = true;
        emit dirtyChanged(true);
    }
}

bool MonasteryEditor::htmlIsEmpty(const QString &html) {
    QString stripped = html;
    stripped.remove(QRegularExpression(QStringLiteral("<[^>]*>")));
    stripped.remove(QStringLiteral("&nbsp;"));
    stripped.remove(QChar(0x00A0));
    return stripped.trimmed().isEmpty() && !html.contains(QStringLiteral("<img"), Qt::CaseInsensitive)
           && !html.contains(QStringLiteral("<input"), Qt::CaseInsensitive);
}

void MonasteryEditor::applyFontSize(int pointSize) {
    if (!m_editor || pointSize <= 0) return;
    QTextCharFormat cf;
    cf.setFontPointSize(static_cast<double>(pointSize));
    m_editor->mergeCurrentCharFormat(cf);
    updateSelectionSignals();
    m_editor->setFocus();
}

void MonasteryEditor::applyFontFamily(const QString &name) {
    if (!m_editor || name.isEmpty()) return;
    QTextCharFormat cf;
    cf.setFontFamilies({name});
    m_editor->mergeCurrentCharFormat(cf);
    updateSelectionSignals();
    m_editor->setFocus();
}

void MonasteryEditor::applyBlockStyle(const QString &tag, const std::function<void(bool applied)> &callback) {
    bool applied = false;
    if (m_editor) {
        const QString t = tag.toLower();
        if (t == QLatin1String("h1")) { m_editor->applyHeadingLevel(1); applied = true; }
        else if (t == QLatin1String("h2")) { m_editor->applyHeadingLevel(2); applied = true; }
        else if (t == QLatin1String("h3")) { m_editor->applyHeadingLevel(3); applied = true; }
        else if (t == QLatin1String("p") || t == QLatin1String("div") || t == QLatin1String("body")) {
            m_editor->applyHeadingLevel(0);
            QTextCursor c = m_editor->textCursor();
            QTextBlockFormat bf = c.blockFormat();
            bf.clearProperty(katsuji::PropBlockquote);
            bf.clearProperty(katsuji::PropCodeBlock);
            c.setBlockFormat(bf);
            applied = true;
        } else if (t == QLatin1String("blockquote")) {
            QTextCursor c = m_editor->textCursor();
            QTextBlockFormat bf = c.blockFormat();
            bf.setHeadingLevel(0);
            bf.setProperty(katsuji::PropBlockquote, true);
            bf.setLeftMargin(24.0);
            c.setBlockFormat(bf);
            applied = true;
        } else if (t == QLatin1String("pre")) {
            QTextCursor c = m_editor->textCursor();
            QTextBlockFormat bf = c.blockFormat();
            bf.setHeadingLevel(0);
            bf.setProperty(katsuji::PropCodeBlock, true);
            c.setBlockFormat(bf);
            QTextCharFormat cf;
            cf.setFontFamilies({QStringLiteral("monospace")});
            m_editor->mergeCurrentCharFormat(cf);
            applied = true;
        }
        updateSelectionSignals();
        m_editor->setFocus();
    }
    if (callback) callback(applied);
}

void MonasteryEditor::applyTheme(const Theme &theme) {
    m_currentTheme = theme;
    if (!m_editor) return;
    const bool prevLoading = m_loading;
    m_loading = true;

    const QString fam = firstFontFamily(theme.editorFont);
    QFont defFont(fam, 12);
    m_editor->document()->setDefaultFont(defFont);
    m_editor->setFont(defFont);
    m_editor->document()->setDocumentMargin(theme.pageAsObject ? 36.0 : 24.0);

    const QString padCss = theme.pageAsObject
        ? QStringLiteral("padding: 8px 24px;")
        : QStringLiteral("padding: 8px 16px;");

    m_editor->setStyleSheet(QStringLiteral(
        "QTextEdit { background-color: %1; color: %2; selection-background-color: %3; selection-color: %4; border: none; %5 }")
        .arg(theme.pageBg, theme.pageText, theme.selectionBg, theme.selectionFg, padCss));

    m_editor->setChecklistColors(QColor(theme.pageText), QColor(theme.accent), QColor(theme.pageBg));
    m_loading = prevLoading;
}

void MonasteryEditor::findText(const QString &needle, bool backward, bool matchCase,
                               const std::function<void(bool found, int index, int total)> &callback) {
    if (!m_editor || needle.isEmpty()) {
        if (callback) callback(false, 0, 0);
        return;
    }
    QTextDocument *doc = m_editor->document();
    QTextDocument::FindFlags flags;
    if (backward) flags |= QTextDocument::FindBackward;
    if (matchCase) flags |= QTextDocument::FindCaseSensitively;

    // Count total occurrences
    QTextDocument::FindFlags fwdFlags = matchCase ? QTextDocument::FindCaseSensitively : QTextDocument::FindFlags();
    int total = 0;
    QTextCursor scan(doc);
    while (!(scan = doc->find(needle, scan, fwdFlags)).isNull()) {
        ++total;
    }

    bool found = m_editor->find(needle, flags);
    if (!found && total > 0) {
        // Wrap around
        QTextCursor wrap(doc);
        wrap.movePosition(backward ? QTextCursor::End : QTextCursor::Start);
        m_editor->setTextCursor(wrap);
        found = m_editor->find(needle, flags);
    }

    int idx = 0;
    if (found) {
        const int curStart = m_editor->textCursor().selectionStart();
        QTextCursor s2(doc);
        int i = 0;
        while (!(s2 = doc->find(needle, s2, fwdFlags)).isNull()) {
            ++i;
            if (s2.selectionStart() == curStart) { idx = i; break; }
        }
    }
    if (callback) callback(found, idx, total);
}

void MonasteryEditor::replaceCurrent(const QString &needle, const QString &replacement, bool matchCase,
                                     const std::function<void(int replaced, int remaining, int index)> &callback) {
    if (!m_editor || needle.isEmpty()) {
        if (callback) callback(0, 0, 0);
        return;
    }
    int replaced = 0;
    QTextCursor cur = m_editor->textCursor();
    const Qt::CaseSensitivity cs = matchCase ? Qt::CaseSensitive : Qt::CaseInsensitive;
    if (cur.hasSelection() && cur.selectedText().compare(needle, cs) == 0) {
        cur.insertText(replacement);
        replaced = 1;
    }
    findText(needle, false, matchCase, [callback, replaced](bool found, int index, int total) {
        if (callback) callback(replaced, total, found ? index : 0);
    });
}

void MonasteryEditor::replaceAll(const QString &needle, const QString &replacement, bool matchCase,
                                 const std::function<void(int replaced)> &callback) {
    if (!m_editor || needle.isEmpty()) {
        if (callback) callback(0);
        return;
    }
    QTextDocument *doc = m_editor->document();
    const QTextDocument::FindFlags flags = matchCase ? QTextDocument::FindCaseSensitively : QTextDocument::FindFlags();
    int count = 0;
    QTextCursor edit(doc);
    edit.beginEditBlock();
    QTextCursor scan(doc);
    while (!(scan = doc->find(needle, scan, flags)).isNull()) {
        scan.insertText(replacement);
        ++count;
    }
    edit.endEditBlock();
    if (callback) callback(count);
}

void MonasteryEditor::requestHeadingFont(
    const std::function<void(const QString &family, int pt,
                             const QString &caretFamily, int caretPt,
                             bool found)> &callback) {
    if (!callback) return;
    if (!m_editor) {
        callback(QString(), 0, QString(), 0, false);
        return;
    }
    const QFont cf = m_editor->textCursor().charFormat().font();
    const QString caretFam = cf.family().isEmpty() ? m_editor->document()->defaultFont().family() : cf.family();
    const int caretPt = static_cast<int>(std::round(cf.pointSizeF() > 0.0 ? cf.pointSizeF() : 12.0));

    for (QTextBlock b = m_editor->document()->begin(); b.isValid(); b = b.next()) {
        if (b.blockFormat().headingLevel() > 0) {
            QFont hf = b.charFormat().font();
            if (b.begin() != b.end()) hf = b.begin().fragment().charFormat().font();
            const QString hFam = hf.family().isEmpty() ? caretFam : hf.family();
            const int hPt = static_cast<int>(std::round(hf.pointSizeF() > 0.0 ? hf.pointSizeF() : 18.0));
            callback(hFam, hPt, caretFam, caretPt, true);
            return;
        }
    }
    callback(caretFam, caretPt, caretFam, caretPt, false);
}

QMenu* MonasteryEditor::createEditorContextMenu() {
    if (!m_editor) return nullptr;
    QMenu *menu = m_editor->createStandardContextMenu();
    if (m_spellChecker.isReady()) {
        QTextCursor wc = m_editor->textCursor();
        wc.select(QTextCursor::WordUnderCursor);
        const QString word = wc.selectedText();
        if (!word.isEmpty() && !m_spellChecker.checkWord(word)) {
            const QStringList suggs = m_spellChecker.suggest(word, 6);
            QAction *firstAct = menu->actions().isEmpty() ? nullptr : menu->actions().first();
            for (const QString &s : suggs) {
                QAction *a = new QAction(s, menu);
                connect(a, &QAction::triggered, this, [this, wc, s]() mutable {
                    wc.insertText(s);
                });
                menu->insertAction(firstAct, a);
            }
            QAction *addAct = new QAction(QStringLiteral("Add \"%1\" to Dictionary").arg(word), menu);
            connect(addAct, &QAction::triggered, this, [this, word]() {
                m_spellChecker.addWord(word);
                runSpellcheck();
            });
            menu->insertAction(firstAct, addAct);
            menu->insertSeparator(firstAct);
        }
    }
    return menu;
}

void MonasteryEditor::printToPdf(const QString &filePath, const QPageLayout &layout) {
    katsuji::PageLayoutConfig cfg;
    const QMarginsF m = layout.margins(QPageLayout::Inch);
    if (m.left() > 0.0) cfg.marginLeftIn = m.left();
    if (m.right() > 0.0) cfg.marginRightIn = m.right();
    if (m.top() > 0.0) cfg.marginTopIn = m.top();
    if (m.bottom() > 0.0) cfg.marginBottomIn = m.bottom();
    QString err;
    const bool ok = m_editor && katsuji::exportPdf(filePath, m_editor->document(), cfg, &err);
    QTimer::singleShot(0, this, [this, filePath, ok]() {
        emit pdfPrintingFinished(filePath, ok);
    });
}
