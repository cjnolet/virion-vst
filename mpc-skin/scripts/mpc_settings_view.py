"""Shared visibility state for the first native Settings page."""

IDENTITY = 'visual.settings.view'
VIEWS = ('Settings', 'Rename Soft Knob', 'Destination List', 'Destination Search',
         'Category 1', 'Category 2', 'Manage Categories', 'New Category', 'Delete Category')
CATEGORY_OFFSET = 3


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
    return c.ui.entry(name, kind, c.ui.obj(('version', 1), ('handleName', 'Data')),
                      bounds, 'Children', 'Hide', 'Always',
                      remap=[('Data', visibility)], invalidating=[visibility])
