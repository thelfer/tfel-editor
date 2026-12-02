/*!
 * \file   tests/TestCommandLine.cxx
 * \brief  tests of the completion of a file name typed in a minibuffer
 *         question: a path is completed whichever separator it is spelled
 *         with, and the completion goes on with that separator.
 * \author Thomas Helfer
 * \date   28/11/2026
 */

#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QFileInfo>
#include <QtCore/QTemporaryDir>
#include <QtTest/QtTest>
#include <QtWidgets/QApplication>

#include "TFEL/GUI/Buffer.hxx"
#include "TFEL/GUI/CommandLine.hxx"
#include "TFEL/GUI/EditorWidget.hxx"
#include "TFEL/GUI/LineEdit.hxx"
#include "TFEL/GUI/SecondaryTask.hxx"

namespace {

  void pump(int n = 4) {
    for (int k = 0; k != n; ++k) {
      QCoreApplication::processEvents();
      QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    }
  }  // end of pump()

  //! \brief an editor of its own, shown with one empty buffer
  struct Editor {
    tfel::gui::EditorWidget ed;
    Editor() : ed(nullptr) {
      this->ed.setMinimumSize(600, 400);
      this->ed.resize(800, 600);
      this->ed.show();
      this->ed.createEmptyBuffer();
      pump(8);
    }
    ~Editor() { pump(4); }
  };  // end of struct Editor

  /*!\brief write a file of the given name in the given directory
   * \param[in] d : directory
   * \param[in] n : name of the file, relative to \c d
   * \param[in] body : content of the file
   */
  void writeFile(const QString& d, const QString& n, const QString& body) {
    QFile f(QDir(d).filePath(n));
    if (!f.open(QIODevice::WriteOnly | QIODevice::Text)) {
      return;
    }
    f.write(body.toUtf8());
    f.close();
  }  // end of writeFile()

  /*!\brief true when the widget is still laid out
   *
   * \note a question which was answered lingers as a live child of the editor
   * until the \c deleteLater its removal asked for runs, so the widget the
   * layout of its parent holds is the one the editor shows
   */
  bool isLaidOut(QWidget& w) {
    auto* const parent = w.parentWidget();
    auto* const layout = (parent != nullptr) ? parent->layout() : nullptr;
    return (layout != nullptr) && (layout->indexOf(&w) >= 0);
  }  // end of isLaidOut()

  //! \return the question the editor waits an answer from
  tfel::gui::CommandLine* liveInput(tfel::gui::EditorWidget& ed) {
    for (auto* const input : ed.findChildren<tfel::gui::CommandLine*>()) {
      if (isLaidOut(*input)) {
        return input;
      }
    }
    return nullptr;
  }  // end of liveInput()

  //! \return the entry of the given question
  tfel::gui::LineEdit* entryOf(tfel::gui::CommandLine& cl) {
    for (auto* const line : cl.findChildren<tfel::gui::LineEdit*>()) {
      if (isLaidOut(*line)) {
        return line;
      }
    }
    return nullptr;
  }  // end of entryOf()

  //! \brief send a key to the given widget
  void press(QWidget* const w, const int k) {
    if (w == nullptr) {
      return;
    }
    auto press_event = QKeyEvent(QEvent::KeyPress, k, Qt::NoModifier);
    QApplication::sendEvent(w, &press_event);
    auto release_event = QKeyEvent(QEvent::KeyRelease, k, Qt::NoModifier);
    QApplication::sendEvent(w, &release_event);
  }  // end of press()

  //! \brief cancel the question the editor waits an answer from, if any
  void dismiss(tfel::gui::EditorWidget& ed) {
    if (auto* const question = liveInput(ed)) {
      question->cancel();
    }
    pump(8);
  }  // end of dismiss()

  /*!\brief ask the question of `Ctrl-X Ctrl-F`, type the given text in its
   * entry and press `Tab`, which is the key the completion is triggered by
   * \return the text the entry holds once the completion has run
   *
   * \note the question a previous call left is cancelled first: the completion
   * is asked of the question the layout holds, and two of them waiting at once
   * would have the older one answered instead
   *
   * \note the question is left waiting: a case which looks at what the
   * completion displayed as a secondary task has to do it before the task goes
   * away with the question
   */
  QString completing(tfel::gui::EditorWidget& ed, const QString& typed) {
    dismiss(ed);
    ed.openFile();
    pump();
    auto* const question = liveInput(ed);
    auto* const entry = (question != nullptr) ? entryOf(*question) : nullptr;
    if (entry == nullptr) {
      // no assertion here: a `QVERIFY2` of a helper which returns a value does
      // not compile, and the case which compares the completion to an expected
      // text fails on the empty text this answers, while the case of the prompt
      // above is the one which says that `Ctrl-X Ctrl-F` asks nothing
      qWarning("`Ctrl-X Ctrl-F` asked no question to complete");
      return QString();
    }
    entry->setText(typed);
    press(entry, Qt::Key_Tab);
    pump();
    return entry->text();
  }  // end of completing()

}  // end of namespace

struct TestCommandLine : QObject {
  Q_OBJECT

 private slots:
  void initTestCase();
  void cleanupTestCase();
  void thePromptOfTheOpenFileQuestionIsClosedByASeparator();
  void aRelativePathTypedWithASlashIsCompleted();
  void anAbsolutePathTypedWithASlashIsCompleted();
  void aPathTypedWithBackslashesIsCompleted();
  void aDirectoryCompletionKeepsTheSeparatorOfThePath();
  void aNameIsCompletedWhateverItsCaseWhereTheFileSystemIgnoresIt();
  void namesDifferingInTheirCaseLeaveWhatHasBeenTyped();
  void aBackslashIsACharacterOfANameWhereItIsNoSeparator();
  void aTildeStandsForTheHomeDirectory();

 private:
  //! directory the fixture files are written in
  QTemporaryDir dir_;
  //! absolute name of \c dir_, spelled the way Qt spells a path
  QString root_;
  //! current directory of the session, which \c cleanupTestCase restores
  QString initialPath_;
  /*!\brief the window every case asks its questions of
   *
   * \note the run holds one window, not one per case: on Windows, destroying a
   * window and building the next one in the same run brought the run down in
   * \c SecondaryTaskManager::removeBuffer, reached by the \c Buffer destructor
   * of the second window (the \c ~EditorWidget body leaves the manager base
   * sub-object behind before \c ~QWidget deletes the buffers, see the warning
   * of \c EditorWidget.hxx, issue #118). It is a defect of the library, not of
   * these cases, and it is intermittent: \c test-editor-widget crashes that way
   * on Windows and passes on a later run of the same binary.
   */
  Editor* shell_ = nullptr;
};

void TestCommandLine::initTestCase() {
  QCoreApplication::setOrganizationName("tfel-editor-tests");
  QCoreApplication::setApplicationName("test-command-line");
  QVERIFY2(dir_.isValid(), "no temporary directory to write the files in");
  root_ = QFileInfo(dir_.path()).absoluteFilePath();
  QVERIFY(QDir(root_).mkpath("sub/deep"));
  QVERIFY(QDir(root_).mkpath("conflict"));
  // the two names share more than the prefix they are asked with, which is
  // what a completion of several candidates is: the common part
  writeFile(root_, "alphabetic.txt", "first\n");
  writeFile(root_, "alphabet.txt", "second\n");
  writeFile(root_, "sub/beta.txt", "third\n");
  // the two names of that directory differ within the prefix they are asked
  // with, which the completion can only tell apart where the file system does
  writeFile(root_, "conflict/ALPHA.TXT", "upper\n");
  writeFile(root_, "conflict/alpha2.txt", "lower\n");
  // the completion of a path holding no separator is that of the current
  // directory, and so is the prompt of a buffer visiting no file: both are
  // pinned to this fixture by the current directory, which `cleanupTestCase`
  // puts back
  initialPath_ = QDir::current().absolutePath();
  QVERIFY(QDir::setCurrent(root_));
  // the window is built once the fixture stands as the current directory: the
  // prompt of a buffer visiting no file starts there, which is what the cases
  // of a relative path complete in
  this->shell_ = new Editor;
}  // end of TestCommandLine::initTestCase

void TestCommandLine::cleanupTestCase() {
  delete this->shell_;
  this->shell_ = nullptr;
  QDir::setCurrent(initialPath_);
}  // end of TestCommandLine::cleanupTestCase

void TestCommandLine::thePromptOfTheOpenFileQuestionIsClosedByASeparator() {
  Editor& e = *this->shell_;
  e.ed.openFile();
  pump();
  auto* const question = liveInput(e.ed);
  QVERIFY2(question != nullptr, "`Ctrl-X Ctrl-F` asked no question");
  auto* const entry = entryOf(*question);
  QVERIFY2(entry != nullptr, "the question of `Ctrl-X Ctrl-F` has no entry");
  const auto prompt = entry->text();
  // the buffer this question was asked in visits no file, so the prompt starts
  // at the directory the question completes in
  QVERIFY2(prompt.startsWith(root_),
           qPrintable("the prompt does not start with the current directory: " +
                      prompt));
  // and it is closed by a separator, which is what makes the next completion
  // start in that directory. The separator is the one Qt spells its paths
  // with, which the completion then goes on with: under Windows, closing the
  // prompt with the separator of the host made a path of two spellings
  QVERIFY2(prompt.endsWith(QLatin1Char('/')),
           qPrintable("the prompt is not closed by a separator: " + prompt));
  // one path, one spelling: the separator which closes the prompt is the one
  // the completion goes on with, so a prompt of two spellings is a completion
  // which answers a path of two spellings
  QVERIFY2(!prompt.contains(QLatin1Char('\\')),
           qPrintable("the prompt mixes the two separators: " + prompt));
  dismiss(e.ed);
}  // end of
   // TestCommandLine::thePromptOfTheOpenFileQuestionIsClosedByASeparator

void TestCommandLine::aRelativePathTypedWithASlashIsCompleted() {
  Editor& e = *this->shell_;
  // a relative path spelled with '/' is a relative path like any other: under
  // Windows this text held no separator at all when only '\' was read as one,
  // and the whole of it was then read as a name of the current directory,
  // which no name of it starts with
  QCOMPARE(completing(e.ed, QStringLiteral("sub/be")),
           QStringLiteral("sub/beta.txt"));
  // several names sharing more than what has been typed are completed with
  // their common part: 'alphabetic.txt' and 'alphabet.txt' share 'alphabet'
  QCOMPARE(completing(e.ed, QStringLiteral("alpha")),
           QStringLiteral("alphabet"));
  dismiss(e.ed);
}  // end of TestCommandLine::aRelativePathTypedWithASlashIsCompleted

void TestCommandLine::anAbsolutePathTypedWithASlashIsCompleted() {
  Editor& e = *this->shell_;
  // that is the report: an absolute path spelled with '/' answered nothing at
  // all under Windows, whatever the directory it named
  QCOMPARE(completing(e.ed, root_ + "/sub/be"), root_ + "/sub/beta.txt");
  // and the completion stays absolute, spelled as it was asked
  QCOMPARE(completing(e.ed, root_ + "/sub/de"), root_ + "/sub/deep/");
  dismiss(e.ed);
}  // end of TestCommandLine::anAbsolutePathTypedWithASlashIsCompleted

void TestCommandLine::aPathTypedWithBackslashesIsCompleted() {
#ifndef Q_OS_WIN
  QSKIP("the backslash separates the directories of a path under Windows only");
#else
  Editor& e = *this->shell_;
  // the same path, spelled with the separator of the Windows file system, is
  // completed in the spelling it was asked in
  auto native = root_;
  const auto asked = native.replace('/', QLatin1Char('\\')) + "\\sub\\be";
  QCOMPARE(completing(e.ed, asked), native + "\\sub\\beta.txt");
  dismiss(e.ed);
#endif
}  // end of TestCommandLine::aPathTypedWithBackslashesIsCompleted

void TestCommandLine::aDirectoryCompletionKeepsTheSeparatorOfThePath() {
  Editor& e = *this->shell_;
  // a path which holds no separator takes the separator of the host, and the
  // unique directory it names is closed by it
  QCOMPARE(completing(e.ed, QStringLiteral("su")),
           QStringLiteral("sub") + QDir::separator());
  // a path typed with '/' is closed by '/' even under Windows: appending the
  // separator of the host there left a path of two spellings in the entry, and
  // the completion of the next name went on with that single '\'
  QCOMPARE(completing(e.ed, QStringLiteral("sub/de")),
           QStringLiteral("sub/deep/"));
  dismiss(e.ed);
}  // end of TestCommandLine::aDirectoryCompletionKeepsTheSeparatorOfThePath

void TestCommandLine::aNameIsCompletedWhateverItsCaseWhereTheFileSystemIgnoresIt() {
#ifndef Q_OS_WIN
  QSKIP("a POSIX file system asks the case of a name, which is a part of it");
#else
  Editor& e = *this->shell_;
  // the Windows file system answers a name whatever the case it is asked in,
  // so the completion which asked for the case of the name answered nothing to
  // a directory found in either spelling of its own name: `sub/BETA.txt` is
  // that file, and the answer is the name as the file system spells it
  QCOMPARE(completing(e.ed, QStringLiteral("SUB\\be")),
           QStringLiteral("SUB\\beta.txt"));
  QCOMPARE(completing(e.ed, QStringLiteral("sub/BETA.txt")),
           QStringLiteral("sub/beta.txt"));
  dismiss(e.ed);
#endif
}  // end of
   // TestCommandLine::aNameIsCompletedWhateverItsCaseWhereTheFileSystemIgnoresIt

void TestCommandLine::namesDifferingInTheirCaseLeaveWhatHasBeenTyped() {
#ifndef Q_OS_WIN
  QSKIP("the two fixture names differ in their case, which a POSIX file system "
        "tells apart");
#else
  Editor& e = *this->shell_;
  // `ALPHA.TXT` and `alpha2.txt` are both completions of `alp` where the file
  // system ignores the case, and they share nothing but the directory: what has
  // been typed is left in the entry rather than shortened to that directory,
  // which is what a completion that erases what was typed would do
  QCOMPARE(completing(e.ed, QStringLiteral("conflict/alp")),
           QStringLiteral("conflict/alp"));
  // and the list of the two names is what tells the user why nothing was
  // inserted: it is a secondary task of the buffer the question was asked in
  QVERIFY2(!e.ed.getSecondaryTasks(&e.ed.getCurrentBuffer()).empty(),
           "the completion of two names of a different case displayed nothing");
  dismiss(e.ed);
#endif
}  // end of TestCommandLine::namesDifferingInTheirCaseLeaveWhatHasBeenTyped

void TestCommandLine::aBackslashIsACharacterOfANameWhereItIsNoSeparator() {
#ifndef Q_OS_WIN
  Editor& e = *this->shell_;
  // where '\' does not separate two directories, it is an ordinary character
  // of a name: the completion of `we` reaches the name which holds one, and not
  // the directory a Windows session would have looked into
  writeFile(root_, "we\\ird.txt", "odd\n");
  QCOMPARE(completing(e.ed, QStringLiteral("we")),
           QStringLiteral("we\\ird.txt"));
  dismiss(e.ed);
#else
  QSKIP("the backslash is the separator of this file system, not a character of "
        "a name");
#endif
}  // end of TestCommandLine::aBackslashIsACharacterOfANameWhereItIsNoSeparator

void TestCommandLine::aTildeStandsForTheHomeDirectory() {
  Editor& e = *this->shell_;
  const auto home = QDir::home().absolutePath();
  auto completion = completing(e.ed, QStringLiteral("~/"));
  QVERIFY2(!completion.contains(QLatin1Char('~')),
           qPrintable("the tilde is not expanded: " + completion));
  QVERIFY2(completion.startsWith(home),
           qPrintable("the tilde does not stand for the home directory: " +
                      completion));
#ifdef Q_OS_WIN
  // the tilde followed by the separator of the host stands for the home
  // directory as well: the old completion read the two characters `~/` and
  // nothing else
  completion = completing(e.ed, QStringLiteral("~\\Do"));
  QVERIFY2(completion.startsWith(home),
           qPrintable("the tilde is not expanded when a '\\' follows it: " +
                      completion));
#endif
  // and the tilde standing alone is the home directory itself, which the
  // completion then lists
  completion = completing(e.ed, QStringLiteral("~"));
  QVERIFY2(!completion.contains(QLatin1Char('~')),
           qPrintable("the tilde alone is not expanded: " + completion));
  dismiss(e.ed);
}  // end of TestCommandLine::aTildeStandsForTheHomeDirectory

QTEST_MAIN(TestCommandLine)

#include "TestCommandLine.moc"

