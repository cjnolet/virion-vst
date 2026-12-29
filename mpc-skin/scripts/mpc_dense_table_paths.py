"""Encode native MPC Path reference surfaces from sampled wavetable frames."""
import math

from mpc_native_curves import native_y
from mpc_native_table_surface import TABLE_PERIODS, focus_depth


TABLE_COUNT = 100
DEFAULT_DEPTH_COUNT = 51
HIGH_DEPTH_COUNT = 100
POINTS_PER_CYCLE = 13
CACHE_SCALE = 2


def _remove_collinear(points):
    """Drop only vertices whose removal leaves the same rounded geometry."""
    result = []
    for point in points:
        if result and point == result[-1]:
            continue
        while len(result) >= 2:
            start, middle = result[-2:]
            incoming_x, incoming_y = middle[0] - start[0], middle[1] - start[1]
            outgoing_x, outgoing_y = point[0] - middle[0], point[1] - middle[1]
            if incoming_x*outgoing_y != incoming_y*outgoing_x:
                break
            if incoming_x*outgoing_x + incoming_y*outgoing_y < 0:
                break
            result.pop()
        result.append(point)
    return result


def _geometry(projection, depth):
    # Lay out the background with the same native envelope cell positions
    # as the live trace. The sample exporter supplies projected levels.
    left, steps = projection.geometry(focus_depth(depth), projection.active_intervals)
    offsets = [0]
    for step in steps:
        for _ in range(3):
            offsets.append(offsets[-1] + step)
    return [CACHE_SCALE*(left + period*offsets[-1] + offset)
            for period in range(TABLE_PERIODS) for offset in offsets]


def _ribbon(samples, x, height, stride):
    if len(samples) != POINTS_PER_CYCLE:
        raise ValueError(f'Expected {POINTS_PER_CYCLE} samples including the cycle endpoint')
    maximum_y = CACHE_SCALE*height - 1
    y = []
    for level in samples[::stride]:
        if not math.isfinite(level) or not 0 <= level <= 1:
            raise ValueError('Wavetable reference levels must be between zero and one')
        y.append(round(CACHE_SCALE*native_y(level, height)))
    # Both cycle endpoints are supplied. Keep a vertical join at the repeat
    # if those two levels differ, and remove an exactly shared vertex.
    line = _remove_collinear(zip(x, y*TABLE_PERIODS))
    upper = [f'{px} {max(0, py-1)}' for px, py in line]
    lower = [f'{px} {min(maximum_y, py+1)}' for px, py in reversed(line)]
    # Repeated pairs after one l command are accepted by the MPC renderer.
    # A one-logical-pixel ribbon works with Path's native filled geometry.
    return 'm ' + upper[0] + ' l ' + ' '.join(upper[1:] + lower) + ' z'


def encode_table_paths(samples, projection, depth_count=DEFAULT_DEPTH_COUNT):
    """Return Path strings with the requested reference depths over two cycles.

    Input samples are ordered by table, normalized depth and oscillator phase.
    Each phase row has 13 projected levels including its endpoint. The existing
    source projection supplies the logical viewport and near/far period widths.
    """
    if len(samples) != TABLE_COUNT:
        raise ValueError(f'Expected {TABLE_COUNT} tables')
    stride, remainder = divmod(POINTS_PER_CYCLE-1, projection.active_intervals)
    if not stride or remainder:
        raise ValueError('Wavetable samples must align with the live phase grid')
    geometries = [_geometry(projection, row/(depth_count-1)) for row in range(depth_count)]
    paths = []
    for table in samples:
        if table is None:
            paths.append('')
            continue
        if len(table) != depth_count:
            raise ValueError(f'Expected {depth_count} reference depths per table')
        paths.append(' '.join(
            _ribbon(row, geometry, projection.height, stride)
            for row, geometry in zip(table, geometries)
        ))
    return paths
