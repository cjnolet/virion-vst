"""Shared visibility state for the first native Settings page."""

from mpc_picker_primitives import component

IDENTITY = 'visual.settings.view'
VIEWS = ('Settings', 'Rename Soft Knob', 'Destination List', 'Destination Search',
         'Category 1', 'Category 2', 'Manage Categories', 'New Category', 'Delete Category')  # Reserved values 4–8.


def handle(c):
    return f'Parameter {c.byid[IDENTITY]}'


def gate(c, first, last=None):
    if last is None:
        return f'IndexedEnabling/{first}/{len(VIEWS)}/{handle(c)}'
    return f'RangedEnabling/{first}/{last}/{len(VIEWS)}/{handle(c)}'


def panel(c, name, kind, bounds, first, last=None):
    visibility = gate(c, first, last)
    # An inactive composite must also have an invalid Data handle. The
    # keyboard repeats the guard so it can never rely on ancestor visibility.
    return component(c.ui,name,kind,bounds,target=visibility,focus='Children',invalid='Hide',
                     gates=[visibility])
