# Coding guidelines

This page gathers the conventions of the code base which are not enforced by
the compiler, the formatter or a review. It is a start: each section is
written down when a choice is made, not before.

## Unit testing

### The framework: `Qt Test`, not `TFEL/Tests`

The `TFEL` project ships its own test framework, `TFEL/Tests`
(`TFEL/Tests/TestCase.hxx`, with `TFEL_TEST_ASSERT`-style macros), and every
other project of the `TFEL` ecosystem uses it. `tfel-editor` does not, for
its GUI tests, and this is deliberate:

- What is under test is a widget: something which only settles once a real
  `QApplication` has run a real event loop. The bugs the tests encode (the
  height of the minibuffer pages, the propagation of a resize, a font change
  reaching every widget) are all about *who is told what, in which order*,
  so a test needs the event loop as part of its fixture, not as an
  inconvenience to work around. `Qt Test` (`Qt6::Test`, `QTEST_MAIN`) provides
  exactly that, with `initTestCase`/`cleanupTestCase` slots and assertions
  which name the expression that failed.
- `Qt Test` is part of the dependency the project already has: it adds no
  third-party library, no new license, and no configure-time requirement
  beyond a component of `Qt`.
- `TFEL/Tests` remains the right tool for code with no event loop — the two
  frameworks are not in conflict, and a future test of, say, a parsing
  utility may well use it. Nothing links `Qt Test` into the library: only the
  test executables do.

### What a test shall test through

Only the public interface. `QSyntaxHighlighter` formats, for instance, are
stored in the document's private extra selections and can not be observed
through public API, so the highlighters are not tested this way. The tests
which need protected members (`minibuffer`, `buffers`) expose them with a
`using` declaration in a subclass, in the test file, rather than making the
production class more public than it needs to be.

### Portability of the assertions

The suite is run headlessly (`QT_QPA_PLATFORM=offscreen`) and is expected to
also pass on a live display, under a window manager. Two traps were paid for:

- A widget shown as its own top-level window does **not** keep the height its
  code asked for: the window manager imposes its own minimum. Show widgets
  inside a host window, as the minibuffer does in the application.
- Absolute pixel heights depend on how the session resolves fonts (the
  offscreen font is not the X11 session font, and the font metrics need not
  agree with the document's line height). Assert equal *increments* per line,
  or equality between two widgets, rather than absolute numbers.

### The one automoc exception

The library declares its `Q_OBJECT` classes through `qt_sources`, which mocs
`<header-dir>/<name>.hxx`; `CMAKE_AUTOMOC` is off everywhere else. The test
classes carry their `Q_OBJECT` in their own `.cxx`, so automoc is enabled
**only** inside `tests/`, and every test file ends with
`#include "<its own name>.moc"`. A new test class with signals or slots
follows the same recipe; it does not add a `.hxx`/`.cxx` pair to the library.

### Other conventions

- The tests are compiled by `build-tests`, never by the default build, and
  run by `check`; a new test executable is registered with
  `add_tfel_editor_test` in `tests/CMakeLists.txt`, which takes care of the
  exclusion from the default build, of `ctest` and of the headless
  environment.
- A test which builds a widget shall isolate the settings first
  (`QCoreApplication::setOrganizationName`/`setApplicationName` in
  `initTestCase`): several widgets read `font/textedit` from `QSettings` when
  they are built, and the tests must neither read the settings of a real
  session nor write into them.
- A test shall call `getCurrentBuffer` (or anything which creates a buffer)
  before any user input is installed on the editor it drives.

## Widgets

### A widget built in a constructor is given its parent

Every widget a constructor builds is built with the widget which shall own it as
parent — in practice `this`, as the members of a dialog are built in the member
initializer list:

~~~~{.cxx}
inelastic_flows(new QComboBox(this)),    // not: new QComboBox
~~~~

A widget with no parent is a **top-level widget** of the application, owned by
nobody until something adopts it. `QLayout::addWidget` reparents what it is
given, so a constructor whose only path runs to the end is safe either way —
which is exactly why the habit is invisible: the missing `this` shows on the
paths where the layout is never reached, and the most common such path is an
early `return`. Handing the parent over changes nothing on the normal path: the
widget is reparented once, to the same widget, one statement earlier than the
layout would have done it.

What the missing parent costs, measured on the dialog of issue #139, whose
constructor returns early when the wizard answers no behaviour description (five
`QComboBox` built with no parent, two `QListView` built with `this`):

- `findChildren<QComboBox *>()` of the dialog answers an empty list on that
  path: a parentless widget is not in the tree of the dialog, so nothing which
  walks the dialog can see, disable, translate or polish the widget;
- `QApplication::topLevelWidgets()` holds the five — and holds them **after the
  dialog is destroyed**, since nothing owns them. That list is the way to count
  what a constructor failed to take over;
- `valgrind --leak-check=full` reports **nothing** about it: a widget the
  application's own list names is *still reachable*, so it never reaches the
  "definitely lost" headline. In that probe the still-reachable total is what
  moves (240 blocks to 84), and the only records naming the dialog's constructor
  are the "still reachable" ones — which is why the issue calls the leak
  invisible.

A test can not reach this: nothing of the `MFront` package is exported, so the
dialog is built by a probe which compiles the sources of the wizard in
(`/tmp/opencode/issue139/probe`), offscreen and on a live display.

See [the description of the unit tests](unit-tests.html).
