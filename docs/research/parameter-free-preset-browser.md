# Parameter-free MPC preset browser investigation

Virion's current MAIN browser uses dedicated non-automatable bindings for
scrolling, search, and multi-category selection. The notes below describe the
earlier investigation into what the MPC SDK could support with UI-local state.

The requested browser must scroll, search by preset name, count matching
presets and combine several categories without using plugin parameters for
these UI elements. A parameter-backed prototype was withdrawn after this
explicit constraint. It was never installed or published.

The initial changes sorted each category by preset title, ignoring case
and bank/category display prefixes. Equal names retain their existing order;
the program catalogue and saved program indices are unchanged. A regression
checks mixed-case factory/user names and all categories of the 256 EDM presets.
That sorting-only change left the parameter schema, generated header, and native skin intact. No new UI parameter is declared.

The reviewed MPC SDK documents `Local/<range>/<id>` handles as integer state
inside the host UI. These can control a panel's visibility without a plugin
parameter. The documented skin actions are Q-Link focus, Show Overlay,
Toggle Switch and Focus Lost. There is no documented custom text/list event
channel from these local handles to the plugin. TextEditOverlay requires a
text-valued handle; ordinary VST parameter handles are numeric. The framework
also supplies no custom-editor or scripted-UI message callback.

Sources: MPC SDK `docs/ui-reference.md` sections 4.2, 6.12 and 7.3, and
`framework/mpc_plugin.h`. This is a finding about the documented SDK surface,
not proof that the proprietary host has no additional internal capabilities.

A parameter-free scroll, search, and multi-category interface would need a
host-supported UI bridge. Such a bridge would deliver
catalogue identities/names/tags to the frontend, keep query/category/scroll
state in that frontend, and invoke preset loading through a program-selection
event. Adding an SDK method without corresponding host support would not make
that channel functional. Reusing hidden parameters or adding one per visible
row/category is not an implementation of this requirement.
