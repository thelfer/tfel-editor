/*!
 * \file  CommandLine.cxx
 * \brief
 * \author Thomas Helfer
 * \date   05/07/2012
 */

#include <QtCore/QDir>
#include <QtCore/QDebug>
#include <QtCore/QFileInfo>
#include <QtCore/QSettings>
#include <QtGui/QKeyEvent>
#include <QtWidgets/QCompleter>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QAbstractItemView>

#include "TFEL/GUI/Utilities.hxx"
#include "TFEL/GUI/EditorWidget.hxx"
#include "TFEL/GUI/Buffer.hxx"
#include "TFEL/GUI/TextEdit.hxx"
#include "TFEL/GUI/CommandLine.hxx"

namespace {

  /*!\brief true if the given character separates two directories of a path
   * \param[in] c : character
   *
   * \note the separator of the host always separates, and so does '/': the
   * Windows file system reads '/' exactly as it reads '\', and Qt spells every
   * path it hands out with '/' (see \c QFileInfo::absoluteFilePath), so a path
   * typed with '/' under Windows is one path of that file system among others.
   * The character '\' is an ordinary character of a name on the other
   * platforms, where it is deliberately not a separator.
   */
  constexpr bool isPathSeparator(const QChar c) {
    return (c == QLatin1Char('/'))
#ifdef Q_OS_WIN
        || (c == QLatin1Char('\\'))
#endif
        ;
  }  // end of isPathSeparator()

  /*!\return the index of the last separator of the given path, -1 if this path
   * holds none
   * \param[in] t : path
   */
  int lastPathSeparatorIndexOf(const QString& t) {
    for (auto i = static_cast<int>(t.size()) - 1; i >= 0; --i) {
      if (isPathSeparator(t.at(i))) {
        return i;
      }
    }
    return -1;
  }  // end of lastPathSeparatorIndexOf()

  /*!\brief true if the given path ends with a separator, that is if it names a
   * directory and not an entry of that directory
   * \param[in] t : path
   */
  bool endsWithPathSeparator(const QString& t) {
    return (!t.isEmpty()) && isPathSeparator(t.at(t.size() - 1));
  }  // end of endsWithPathSeparator()

  /*!\return the separator a completion of the given path shall be spelled
   * with, which is the last separator that path holds, and the separator of
   * the host when it holds none
   * \param[in] t : path
   *
   * \note a path is completed in the style it is typed in: the person who
   * completed `C:/src/de` under Windows gets `C:/src/deep/`, not the same path
   * with a single `\` stuck at its end.
   */
  QChar pathSeparatorOf(const QString& t) {
    const auto i = lastPathSeparatorIndexOf(t);
    return (i == -1) ? QDir::separator() : t.at(i);
  }  // end of pathSeparatorOf()

  /*!\brief the case a file name is matched with when the completion looks for
   * the completions of what was typed
   *
   * \note a Windows file system answers a name whatever the case it is asked
   * in, so a completion which asked for the case would answer nothing to `doc`
   * in a directory holding `Documents`, which reads as a completion which does
   * not work. The case of a name is a part of the name on the other platforms
   * and is asked for there.
   */
#ifdef Q_OS_WIN
  constexpr auto file_name_case_sensitivity = Qt::CaseInsensitive;
#else
  constexpr auto file_name_case_sensitivity = Qt::CaseSensitive;
#endif

}  // end of anonymous namespace

namespace tfel::gui {

  CommandLine::CustomLineEdit::CustomLineEdit(EditorWidget& q, CommandLine& p)
      : LineEdit(q, &p), lineEdit(p) {}  // end of CustomLineEdit

  CommandLine::CustomLineEdit::~CustomLineEdit() {
    delete this->c_;
  }  // end of ~CustomLineEdit()

  void CommandLine::CustomLineEdit::setCompleter(QCompleter* const c,
                                                 const bool) {
    if (c == nullptr) {
      return;
    }
    delete this->c_;
    this->c_ = c;
    // the completer is never installed on the widget: a line edit owning a
    // completer inserts, and selects, the first completion matching its text
    // as soon as the user types, whereas the completion is performed by
    // complete() in the other case
  }  // end of setCompleter

  QCompleter* CommandLine::CustomLineEdit::completer() const {
    return this->c_;
  }  // end of completer

  void CommandLine::setInputHistory(const QStringList& h) {
    if (this->input != nullptr) {
      this->input->setInputHistory(h);
    }
  }

  void CommandLine::setInputHistorySettingAddress(const QString& a) {
    this->inputHistorySettingAddress = a;
    QSettings s;
    this->setInputHistory(s.value(a).toStringList());
  }

  bool CommandLine::CustomLineEdit::event(QEvent* ev) {
    if (ev->type() == QEvent::KeyPress) {
      auto* kev = static_cast<QKeyEvent*>(ev);
      if (kev->key() == Qt::Key_Tab) {
        // complete() is called whatever the completer is as a line edit may
        // gather the completions by itself, without any completer (see
        // FilePathUserInput::FilePathLineEdit)
        this->complete();
        ev->accept();
        return true;
      }
    }
    return LineEdit::event(ev);
  }  // end of event

  void CommandLine::CustomLineEdit::keyPressEvent(QKeyEvent* ev) {
    const auto k = ev->key();
    const auto m = ev->modifiers();
    const auto ctrl = m == Qt::ControlModifier;
    if ((ctrl) && (k == Qt::Key_G)) {
      if (auto* qle = qobject_cast<CommandLine*>(this->parent());
          qle != nullptr) {
        qle->cancel();
      }
      return;
    }
    if ((ctrl) && (k == Qt::Key_M)) {
      auto qle = qobject_cast<CommandLine*>(this->parent());
      if (qle != nullptr) {
        qle->userEditingFinished();
      }
      return;
    }
    LineEdit::keyPressEvent(ev);
  }  // end of keyPressEvent

  void CommandLine::CustomLineEdit::complete() {
    auto b = bool{};
    const auto c = this->findCompletion(b);
    if (!c.isEmpty()) {
      this->insertCompletion(c, b);
    }
    // the completions are displayed once the text has been updated: they are
    // hidden each time the text of the line edit changes
    if (this->completionList.size() > 1) {
      this->lineEdit.showCompletions(this->extractBaseForCompletion(c),
                                     this->completionList);
    }
  }  // end of CustomLineEdit::complete

  QString CommandLine::CustomLineEdit::findCompletion(bool& b) {
    QStringList cs;
    if (auto* const c = this->completer(); c != nullptr) {
      c->setCompletionPrefix(this->text());
      for (int i = 0; c->setCurrentRow(i); i++) {
        cs.append(c->currentCompletion());
      }
    }
    return this->handleCompletions(cs, cs, b);
  }  // end of findCompletion

  QString CommandLine::CustomLineEdit::handleCompletions(const QStringList& cs,
                                                         const QStringList& ns,
                                                         bool& b) {
    b = cs.size() == 1;
    // a single completion needs no display, and no name is kept for it as
    // it is inserted in the line edit
    this->completionList = (cs.size() > 1) ? ns : QStringList();
    return commonPart(cs);
  }  // end of handleCompletions

  void CommandLine::CustomLineEdit::insertCompletion(const QString& c,
                                                     const bool) {
    // the text of the line edit is completed with the common part of all the
    // completions, which is the unique completion when there is only one
    this->setText(c);
  }  // end of insertCompletion

  QString CommandLine::CustomLineEdit::extractBaseForCompletion(
      const QString& r) {
    return r;  //    return "";
  }            // end of extractBaseForCompletion

  void CommandLine::CustomLineEdit::handleShortCut(
      const int k1, const Qt::KeyboardModifiers m, const int k2) {
    if ((k1 == Qt::Key_X) && (m == Qt::NoModifier) && (k2 == Qt::Key_O)) {
      auto qle = qobject_cast<CommandLine*>(this->parent());
      if (qle != nullptr) {
        if (!qle->isBlocking()) {
          this->editor.getCurrentBuffer().focusMainFrame();
        }
      }
      return;
    }
    LineEdit::handleShortCut(k1, m, k2);
  }  // end of handleShortCut

  CommandLine::CommandLine(const QString& l, EditorWidget& p, const bool b)
      : QWidget(&p),
        editor(p),
        buffer(&p.getCurrentBuffer()),
        // vl(new QVBoxLayout),
        hl(new QHBoxLayout),
        label(new QLabel(this)),
        input(nullptr),
        completions(nullptr),
        scompletions(nullptr),
        isUserEditingFinished(false) {
    this->setBackgroundRole(QPalette::Base);
    this->setContentsMargins(0, 0, 0, 0);
    QSizePolicy s;
    s.setHorizontalPolicy(QSizePolicy::Fixed);
    s.setVerticalPolicy(QSizePolicy::Fixed);
    this->label->setSizePolicy(s);
    this->label->setFocusPolicy(Qt::NoFocus);
    this->label->setContentsMargins(0, 0, 0, 0);
    this->label->setLineWidth(0);
    // the label is top aligned: when the input grows because the text typed
    // requires several lines, the label stays on the first line, as it did when
    // the input could not be taller than the label. The alignment of the label
    // itself is not enough: a label which is Fixed in the vertical direction is
    // given the height of its own content and the layout centres that height in
    // the row the input takes
    this->label->setAlignment(Qt::AlignTop | Qt::AlignHCenter);
    this->setLabel(l);
    //    this->hl->setMargin(0);
    this->hl->setSpacing(0);
    this->hl->setContentsMargins(0, 0, 0, 0);
    // this->setStyleSheet("background: rgba(255,255,255,100%)");
    // this->label->setStyleSheet("background: rgba(255,255,255,100%)");
    this->hl->addWidget(this->label, 0, Qt::AlignTop);
    // this->vl->setMargin(0);
    // this->vl->setSpacing(0);
    // this->vl->setContentsMargins(0,0,0,0);
    // this->vl->addLayout(this->hl);
    // this->completions->hide();
    // this->completions->setFocusPolicy(Qt::NoFocus);
    // this->completions->setContentsMargins(0,0,0,0);
    // this->vl->addWidget(this->completions);
    if (b) {
      this->setLineEdit(new CustomLineEdit(p, *this));
    }
    this->setLayout(this->hl);
  }  // end of CommandLine::CommandLine

  bool CommandLine::isBlocking() const {
    return false;
  }  // end of CommandLine::isBlocking

  Buffer* CommandLine::getBuffer() const {
    return this->buffer.data();
  }  // end of CommandLine::getBuffer

  bool CommandLine::isWaitingForAnAnswer() const {
    return !this->isUserEditingFinished;
  }  // end of CommandLine::isWaitingForAnAnswer

  void CommandLine::hideCompletions() {
    // the buffer the input was raised in can be killed while the input waits,
    // and the completion list is a page of that buffer: an input which outlives
    // both has no completion list left to hide
    if (auto* const b = this->buffer.data()) {
      b->hideSecondaryTask(this->scompletions.data());
    }
  }  // end of CommandLine::hideCompletions

  void CommandLine::showCompletions(const QString& b, const QStringList& cl) {
    // the buffer of the input is the one the list is a secondary task of, which
    // is not necessarily the current one; it can have been killed while this
    // input waited, and there is then nowhere left to show the completions
    auto* const buf = this->buffer.data();
    if (buf == nullptr) {
      return;
    }
    if (this->completions == nullptr) {
      this->completions = new TextEdit(this->editor, *buf);
      if (this->completions == nullptr) {
        return;
      }
      this->completions->setReadOnly(true);
      this->scompletions =
          buf->attachSecondaryTask("*completions*", this->completions);
      QObject::connect(this, &CommandLine::textChanged, this,
                       &CommandLine::hideCompletions);
    }
    this->completions->clear();
    // the directory in which the completion is performed is displayed as the
    // completions may hold file names only and as the text of the line edit is
    // not the same any more once the completion has been inserted
    auto h = QString("Possible completions");
    if (!b.isEmpty()) {
      h += " for '" + b.toHtmlEscaped() + "'";
    }
    // the completions are escaped as the table below is inserted as html and
    // a completion holding characters such as '<' would not be displayed
    // otherwise
    this->completions->insertHtml("<font color=\"blue\">" + h + " :</font>");
    const auto d = cl.size() / 2;
    const auto m = cl.size() % 2;
    QString table = "<table border=\"0\" cellpadding=\"0\" cellspacing=\"0\">";
    for (int i = 0; i != d; ++i) {
      QString l;
      l = "<tr>";
      l += "<td width=\"45%\">" + cl[i * 2].toHtmlEscaped() + "</td>";
      l += "<td width=\"45%\">" + cl[i * 2 + 1].toHtmlEscaped() + "</td>";
      l += "</tr>";
      table += l;
    }
    QString ll;
    if (m == 1) {
      ll = "<tr>";
      ll += "<td width=\"45%\">" + cl[d * 2].toHtmlEscaped() +
            "</td>"
            "<td width=\"45%\"></td>";
      ll += "</tr>";
      table += ll;
    }
    table += "</table>";
    this->completions->insertHtml(table);
    // the task is displayed through Buffer so that the secondary task registry
    // records it as visible: that registry is what restores the tab widget once
    // the buffer is current again, see Buffer::refreshSecondaryTaskTabWidget
    buf->showSecondaryTask(this->scompletions.data());
  }  // end of CommandLine::showCompletions

  void CommandLine::setLabel(const QString& l) {
    this->label->setText("<font color=blue> " + l + " </font>");
  }

  void CommandLine::changeFont(const QFont& f) {
    // the prompt has no font of its own: it is given the one of this widget by
    // Qt, which resolves the font of a child from its parent as long as the
    // child was not given an explicit font
    this->QWidget::setFont(f);
    if (this->input != nullptr) {
      // the font of the entry is an explicit one (see setLineEdit), which Qt
      // does not replace with the font of the parent widget
      this->input->setFont(f);
      // the prompt leaves the room the entry draws its first line in free, so
      // that the two start on the same line; that room is shared between the
      // frame of the entry and the margin of its document, both of which a
      // change of the font or of the style may touch
      this->label->setContentsMargins(0, this->input->firstLineTop(), 0, 0);
    }
    if (this->completions != nullptr) {
      // the list of completions is a text edit which read the font of the text
      // edits when it was built; it is a secondary task of the buffer only
      // while it is displayed, so it may be out of the tab widget of the
      // secondary tasks, which is where Buffer::changeFont looks
      this->completions->setFont(f);
    }
  }  // end of changeFont

  void CommandLine::keyPressEvent(QKeyEvent* e) {
    if (this->input == nullptr) {
      return;
    }
    this->input->event(e);
  }

  void CommandLine::setLineEdit(CommandLine::CustomLineEdit* const i) {
    if (i == nullptr) {
      return;
    }
    if (this->input != nullptr) {
      this->hl->removeWidget(this->input);
      QObject::disconnect(this->input,
                          &CommandLine::CustomLineEdit::returnPressed, this,
                          &CommandLine::userEditingFinished);
      QObject::disconnect(this->input,
                          &CommandLine::CustomLineEdit::textChanged, this,
                          &CommandLine::inputTextChanged);
      this->input->deleteLater();
    }
    this->input = i;
    this->input->setContentsMargins(0, 0, 0, 0);
    this->input->setFont(this->label->font());
    this->input->setFrameShape(QFrame::NoFrame);
    // the prompt and the text of the entry start on the same line: the entry
    // draws the first line of its content below its own top edge, by the frame,
    // the margins of the view port and the margin of the document, and the
    // label leaves the same room free, else the prompt of an entry taking
    // several lines is drawn on the top edge of the row, above the line being
    // typed
    this->label->setContentsMargins(0, this->input->firstLineTop(), 0, 0);
    // this->input->setStyleSheet("background: rgba(255,255,255,100%)");
    this->hl->addWidget(this->input);
    QObject::connect(this->input, &CommandLine::CustomLineEdit::returnPressed,
                     this, &CommandLine::userEditingFinished);
    QObject::connect(this->input, &CommandLine::CustomLineEdit::textChanged,
                     this, &CommandLine::inputTextChanged);
  }

  void CommandLine::userEditingFinished() {
    if (!this->isUserEditingFinished) {
      this->isUserEditingFinished = true;
      auto h = this->input->getInputHistory();
      h.append(this->input->text());
      if (h.size() > 100) {
        // number of elements to be erased
        const auto ne = h.size() - 100;
        for (auto i = 0; i != ne; ++i) {
          h.removeAt(0);
        }
      }
      this->input->setInputHistory(h);
      if (!this->inputHistorySettingAddress.isEmpty()) {
        QSettings s;
        s.setValue(this->inputHistorySettingAddress, h);
      }
      this->treatUserInput();
      emit finished(this);
    }
  }  // end of CommandLine::userEditingFinished()

  void CommandLine::cancel() {
    QObject::disconnect(this->input,
                        &CommandLine::CustomLineEdit::returnPressed, this,
                        &CommandLine::userEditingFinished);
    this->isUserEditingFinished = true;
    emit finished(this);
  }  // end of CommandLine::cancel()

  void CommandLine::setFocus() {
    this->input->setFocus();
  }  // end of CommandLine::setFocus()

  void CommandLine::inputTextChanged(const QString& t) { emit textChanged(t); }

  CommandLine::~CommandLine() {
    if ((this->completions != nullptr) && (this->scompletions != nullptr)) {
      // the buffer the input was raised in may be gone: one which outlived it
      // has no secondary task left to remove from it
      if (auto* const b = this->buffer.data()) {
        b->removeSecondaryTask(this->scompletions.data());
      }
    }
    // emitted here, and not through QObject::destroyed, so that the receiver
    // still finds a live QWidget: at this point the QWidget part of the object
    // is intact, whereas QObject::destroyed only fires after ~QWidget has run.
    emit destroying(this);
  }  // end CommandLine::~CommandLine()

  struct YesOrNoUserInput::YesOrNoLineEdit : CommandLine::CustomLineEdit {
    YesOrNoLineEdit(EditorWidget& q, CommandLine& p)
        : CustomLineEdit(q, p) {}  // end of YesOrNoLineEdit

    void keyPressEvent(QKeyEvent* ev) override {
      if ((ev->modifiers() == Qt::ControlModifier) &&
          (ev->key() == Qt::Key_G)) {
        auto qle = qobject_cast<CommandLine*>(this->parent());
        if (qle != nullptr) {
          qle->cancel();
        }
        return;
      }
      if ((ev->modifiers() == Qt::ControlModifier) &&
          (ev->key() == Qt::Key_O)) {
        auto* qle = qobject_cast<CommandLine*>(this->parent());
        if (qle != nullptr) {
          if (!qle->isBlocking()) {
            this->editor.getCurrentBuffer().setFocus();
            this->editor.getCurrentBuffer().focusMainFrame();
          }
        }
      }
      if (((ev->modifiers() == Qt::NoModifier) && (ev->key() == Qt::Key_Y)) ||
          ((ev->modifiers() == Qt::NoModifier) && (ev->key() == Qt::Key_N))) {
        if (ev->key() == Qt::Key_Y) {
          this->setText("y");
        }
        if (ev->key() == Qt::Key_N) {
          this->setText("n");
        }
        auto* qle = qobject_cast<CommandLine*>(this->parent());
        qle->userEditingFinished();
      }
    }
  };

  YesOrNoUserInput::YesOrNoUserInput(const QString& i, EditorWidget& p)
      : CommandLine(QObject::tr("%1 (y or n)").arg(i), p, false) {
    this->setLineEdit(new YesOrNoLineEdit(p, *this));
  }  // end of YesOrNoUserInput::YesOrNoUserInput

  struct FilePathUserInput::FilePathLineEdit : CommandLine::CustomLineEdit {
    FilePathLineEdit(EditorWidget& q, CommandLine& p) : CustomLineEdit(q, p) {}

   protected:
    void complete() override {
      // '~' at the beginning of the text stands for the home directory,
      // followed by whichever separator the rest of the path is spelled with,
      // and alone for the home directory itself
      auto t = this->text();
      if (t.startsWith(QLatin1Char('~'))) {
        const auto homePath = QDir::home().absolutePath();
        if (t.size() == 1) {
          // nothing but the tilde: the completion starts in the home
          // directory, which is spelled with the separator Qt spells its own
          // paths with, as every separator of the completion is then that one
          this->setText(homePath + QLatin1Char('/'));
        } else if (isPathSeparator(t.at(1))) {
          // the separator which follows the tilde is kept, whichever it is, as
          // it is the one the completion of the home directory goes on with. A
          // name which merely starts with a tilde (`~foo.txt` of the current
          // directory) is left alone, as it always was
          this->setText(homePath + t.mid(1));
        }
      }
      CommandLine::CustomLineEdit::complete();
    }  // end of complete

    QString findCompletion(bool& b) override {
      auto ns = QStringList();
      return this->handleCompletions(this->completingPaths(ns), ns, b);
    }  // end of findCompletion

    void insertCompletion(const QString& c, const bool b) override {
      if (c.size() < this->text().size()) {
        // the completions differ in their case within what has been typed,
        // which only happens where the file system does not care about the
        // case: there is nothing left to insert, and what was typed is left
        // untouched. The list of the completions is displayed all the same by
        // \c complete, which is what tells the user why nothing happened.
        return;
      }
      // a separator is appended to a completion which is an unique directory,
      // as it can not be completed any further and the separator makes the
      // next completion start within this directory. It is the separator the
      // completed path is spelled with, so that a path typed with '/' keeps
      // that separator under Windows instead of ending with a single '\'.
      if ((b) && (QFileInfo(c).isDir()) && (!endsWithPathSeparator(c))) {
        this->setText(c + pathSeparatorOf(c));
        return;
      }
      this->setText(c);
    }  // end of insertCompletion

    QString extractBaseForCompletion(const QString& c) override {
      QFileInfo f(c);
      auto d = f.dir().absolutePath();
      if (!endsWithPathSeparator(d)) {
        // \c QFileInfo spells the paths it answers with '/', which is the
        // separator this base is therefore completed with
        d += QLatin1Char('/');
      }
      return d;
    }

   private:
    /*!
     * \return the paths of the files and directories which can complete the
     * text of the line edit
     * \param[out] ns : name under which each path is displayed
     *
     * \note A `QCompleter` backed by a `QFileSystemModel` can not be used
     * here: such a completer only looks at the rows held by the invisible root
     * of its model, that is the root directory itself, and there is no way to
     * give it another root index since Qt 6. It systematically returns either
     * no completion, or the root directory for an empty text.
     */
    QStringList completingPaths(QStringList& ns) const {
      auto cs = QStringList();
      ns.clear();
      const auto t = this->text();
      // the text is split between the directory in which the completion is
      // performed and the beginning of the name to complete.
      //
      // Both spellings of the separator are looked for, and not the separator
      // of the host only: a path typed with '/' under Windows names a
      // directory of that file system exactly as the same path written with
      // '\' does, and it is even the spelling every path the editor answers
      // with (see \c QFileInfo::absoluteFilePath). Reading only the host
      // separator left the whole text to be read as a name of the current
      // directory, which answers no completion at all: that is why the
      // completion of `C:/Users/me/do` did nothing under Windows until a '\'
      // was typed somewhere of that path.
      const auto i = lastPathSeparatorIndexOf(t);
      // the directory is the text up to and including that separator: a path
      // which ends with a separator is the directory it names, and a path
      // which starts with one is a path of the root directory (of the current
      // drive under Windows). A drive letter which is not closed by a
      // separator (`C:src`) is no directory to complete in: it holds no
      // separator, so the completion is that of the current directory, which
      // answers nothing such a name can complete.
      const auto d = (i == -1) ? QString(".") : t.left(i + 1);
      const auto n = t.mid(i + 1);
      const auto dir = QDir(d);
      if (!dir.exists()) {
        return cs;
      }
      // the text of the line edit is kept as a prefix, so that a relative
      // path is completed as a relative path and an absolute one as an
      // absolute path, both keeping the separator they are typed with
      const auto p = (i == -1) ? QString() : t.left(i + 1);
      const auto sep = pathSeparatorOf(t);
      const auto f = QDir::AllEntries | QDir::Hidden | QDir::NoDotAndDotDot;
      for (const auto& e : dir.entryInfoList(f, QDir::Name | QDir::DirsFirst)) {
        const auto& n2 = e.fileName();
        if (!n2.startsWith(n, file_name_case_sensitivity)) {
          continue;
        }
        cs.append(p + n2);
        // a separator is appended to the directories as they are displayed in
        // the completions buffer, where they shall be distinguished from the
        // files, and as it is what the line edit holds once such a completion
        // is inserted
        ns.append(e.isDir() ? (n2 + sep) : n2);
      }
      // the names of the completions are the ones displayed in the
      // completions buffer: they are truncated as the buffer would be flooded
      // with the whole content of a directory when nothing is typed. The
      // common part is computed from all the completions anyway
      constexpr auto max_nb_of_displayed_completions = 100;
      if (ns.size() > max_nb_of_displayed_completions) {
        ns = ns.mid(0, max_nb_of_displayed_completions);
        ns << "...";
      }
      return cs;
    }  // end of completingPaths
  };

  FilePathUserInput::FilePathUserInput(const QString& i, EditorWidget& p)
      : CommandLine(i, p) {
    this->setLineEdit(new FilePathLineEdit(p, *this));
  }  // end of FilePathUserInput

}  // end of namespace tfel::gui
