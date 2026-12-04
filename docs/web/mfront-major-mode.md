This page describes the `MFront` major mode.

This mode is dedicated to:

- Editing `MFront` files.
- Analysing and compiling `MFront` files.

# Main features

![Editing an `MFront` file](img/mfront/screenshot1.png "Editing an
`MFront` file")

- Completion of `MFront` keywords. Keywords depends on the currently
  used `DSL`.
- Ease implementation of `MFront` files for providing wizards.
- Easy access to the command-line documentation of each keyword.
- Easy access to the `MFront` documentation.
- Easy access of implementations provided by the `MFrontGallery` project (if
  installed). This requires the `MFRONTGALLERYHOME` environment variable
  to be defined.
- Easy access of implementations provided by a user defined material
  management project (build on the basis of the `MFrontGallery`
  project). This requires the `MFMHOME` environment variable to be
  defined.

## Access to implementations provided by the `MFrontGallery` project

![Accessing an implementation provided by the `MFrontGallery`
project](img/mfront/screenshot-import-mfm.png
"Accessing an implementation provided by the `MFrontGallery` project (Debian Jessie)")

## The inelastic flows of the `StandardElastoViscoPlasticity` brick

The page of the behaviour wizard which configures the
`StandardElastoViscoPlasticity` brick asks for the inelastic flows one
after the other, and a flow which has been given was kept out of sight:
the page held them but showed nothing, so a flow with a wrong parameter
could only be reached by filling the whole page again.

The page now lists the flows it holds, under a `Inelastic flows` label
which names that list, and the three buttons below the list work on it:

| Button | What it does |
|--------|--------------|
| `Add` | asks a new flow and adds it to the list |
| `Modify` | reopens the dialog with the selected flow already filled in |
| `Remove` | takes the selected flow out of the list |

An entry names the flow and the stress criterion it is drawn from —
`Plastic (criterion: Mises)` — and adds the plastic potential when the
flow is not associated: `Norton (criterion: Mises, plastic potential:
Hosford1972)`. Two flows can differ by their hardening rules only, so the
whole description — the flow, the criterion, the potential and each
hardening rule — stands in the tool tip of the entry.

`Modify` and `Remove` work on the selected flow and are disabled while the
list selects none, which is the state of an empty list and of a list whose
entry has been clicked away. A modification keeps the place and the
selection of the flow it rewrote; a removal selects the flow which takes its
place, and the dialog refusing a modification leaves the flow exactly as it
was. Double-clicking an entry is the same request as `Modify`: the dialog
reopens with the flow of the entry the pointer was on, whether or not that
entry was the selected one, and a double-click on the empty space below the
entries asks nothing. What the list holds is what the page writes: the
behaviour description it generates carries one `inelastic_flow:` entry per
flow of the list, in their order, so removing a flow here is the way to take
it out of a file which already holds one.

## Taking a hardening rule back in the dialog which asks an inelastic flow

The dialog which asks one inelastic flow — the `Add` button of the page
above, and the `Modify` button on a flow of that list — offers, for each
kind of hardening rule, a list of the rules chosen so far, a combo box of
the names MFront registers, and an `Add` button. It offered no way back: a
rule added by mistake stayed in the list until the whole dialog was
rejected and opened again, which loses the flow, the criterion, the plastic
potential and the rules of the other kind with it. Since that page reopens
the same dialog for a modification, taking a rule back is an ordinary edit
and not an escape hatch.

Each list now stands under a label of its own — `Isotropic hardening
rules`, `Kinematic hardening rules` — as the flow, the criterion and the
potential each do, and has two buttons on the row below it:

| Button | What it does |
|--------|--------------|
| `Add` | appends the name the combo box names to the list, and selects it |
| `Remove` | takes the selected rule out of the list |

`Remove` is disabled while its list selects no rule, which is the state of
an empty list and of a list whose rules have all been clicked away. Adding a
rule selects it, so the hand which presses `Remove` just after an `Add`
takes that rule straight back; a removal selects the rule which takes the
place of the one removed, and the last rule of the list when the removed one
was the last, which keeps the button live until the list is empty. A combo
box which names nothing adds nothing: the empty name would be a row the list
shows as nothing and the file writes as `isotropic_hardening: ""`. The rules
of a flow which is being modified are put in the lists whole and none of them
is selected, so the first click on a rule is what gives its `Remove` button
back.

What the two lists hold is what the file carries: the options the page writes
for the brick name one `isotropic_hardening` entry and one
`kinematic_hardening` entry per rule of the list, in their order.

The two lists are **not** editable in place, and a double click on a rule
does nothing. The rows of the lists are editable rows, which the default
triggers of such a view turn into a text editor opened over the rule: what is
typed there is checked against nothing and reaches the file as the name of a
hardening rule, so editing is turned off and the names the lists hold are
exactly those the combo boxes offer. Double-clicking is left inert rather
than bound to a removal because a removal in a dialog has no confirmation and
no way back, and the press which begins a double click has already selected
the row it would then delete.

# Shortcuts

