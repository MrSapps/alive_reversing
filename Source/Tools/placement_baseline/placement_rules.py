"""Today's rules for where Abe can use an object by standing in it, and what is standing where, as functions.

Everything here repeats what the game does now (the source line is next to each rule); nothing is a proposal.
Coordinates are the game's (the TLV's rectangle is top left and bottom right, both inclusive in a lookup).
"""

# Grid: relive_lib/Grid.cpp. A position Abe stands at is one SnapToXGrid leaves alone.


def snap_to_x_grid(is_ae, scale, x):
    """SnapToXGrid_AE (Grid.cpp:148) / SnapToXGrid_AO (Grid.cpp:119); scale is 1 or 0.5."""
    if is_ae:
        if scale == 0.5:
            v = (x % 375 - 6) % 13  # C++ % on a possibly negative left side: x is never negative here
            return x - v + 13 if v >= 7 else x - v
        v = (x - 12) % 25
        return x - v + 25 if v >= 13 else x - v
    if scale == 0.5:
        v = (x - 11) % 13
        return x - v + 13 if v >= 7 else x - v
    v = (x - 15) % 25
    return x - v + 25 if v >= 13 else x - v


def snap_world(is_ae, scale, x):
    """The x the game snaps a position at world x to. AE's snap takes the camera width (375) out itself (x % 375). AO's is camera
    relative: AliveLibAO/BaseAliveGameObject.cpp:882 and Abe.cpp:218 snap x minus the camera's left (a multiple of 1024) and add it
    back, so AO's grid shifts with the camera (1024 is not a multiple of 25 or of 13)."""
    if is_ae:
        return snap_to_x_grid(True, scale, x)
    cam = (x // 1024) * 1024
    return cam + snap_to_x_grid(False, scale, x - cam)


def grid_size(scale):
    """ScaleToGridSize (Grid.cpp:3)"""
    return 13 if scale == 0.5 else 25


def is_grid_x(is_ae, scale, x):
    return snap_world(is_ae, scale, x) == x


def grid_xs_in(is_ae, scale, left, right):
    """The x positions in left..right (inclusive: the TLV lookup's test, AE Path.cpp:136) Abe can stand at."""
    return [x for x in range(left, right + 1) if is_grid_x(is_ae, scale, x)]


# Collision lines: path.json's "collisions": x, y, w, h are x1, y1, x2, y2 (w and h are the other end, not a size).
FLOOR = {1.0: 'floor', 0.5: 'background_floor'}
RAY_HITS = {1.0: ('floor', 'ceiling', 'wall_left', 'wall_right'),
            0.5: ('background_floor', 'background_ceiling', 'background_wall_left', 'background_wall_right')}


def line_y_at(line, x):
    """The y of a (non vertical) line at x, or None if x is outside it."""
    x1, y1, x2, y2 = line['x'], line['y'], line['w'], line['h']
    if x1 == x2:
        return None
    if x1 > x2:
        x1, y1, x2, y2 = x2, y2, x1, y1
    if x < x1 or x > x2:
        return None
    return y1 + (y2 - y1) * (x - x1) / (x2 - x1)


def floors_at(lines, scale, x, top, bottom):
    """The floor y's at x inside top..bottom: where Abe's feet can be for a lookup rectangle there (Abe.cpp:2453:
    his own position is the point looked up)."""
    result = []
    for line in lines:
        if line['line_type'] == FLOOR[scale]:
            y = line_y_at(line, x)
            if y is not None and top <= y <= bottom:
                result.append(y)
    return sorted(result)


def raycast(lines, types, x, y_from, y_to):
    """The nearest hit of a vertical ray from y_from down to y_to against lines of those types (Collisions::Raycast),
    as the y of the line there. Vertical lines (walls) are not hit at a point and are skipped."""
    hits = []
    for line in lines:
        if line['line_type'] in types:
            y = line_y_at(line, x)
            if y is not None and y_from <= y <= y_to:
                hits.append(y)
    return min(hits) if hits else None


def tlv_rect(tlv):
    b = tlv['base']
    return b['top_left_x'], b['top_left_y'], b['bottom_right_x'], b['bottom_right_y']


def scale_of(tlv):
    return 0.5 if tlv.get('scale') == 'half' else 1.0


def door_exit(is_ae, target_tlv, lines, target_level=None):
    """Where Abe comes out of a door. X is the middle of the target door's rectangle (TL.x + (BR.x - TL.x) / 2), snapped
    to the grid (MapFollowMe). Y is the first hit of a vertical ray from the rectangle's top to its bottom.
    AE (AliveLibAE/Abe.cpp:7117-7138): mask floor, ceiling or walls of Abe's scale; no hit: Y is the rectangle's top.
    AO (AliveLibAO/Abe.cpp:9040-9215, eSetNewAbePosition_5): the same X (Width() / 2 + TL.x is the same middle), but mask
    FLOOR OR WALLS (no ceiling), and no hit leaves Y as it was (Abe's old Y: returned as None). Abe's scale is the door's
    scale for a basic door; a trial or hub door makes him half scale unless the level is rupture_farms_return.
    Returns (x, y or None, hit)."""
    l, t, r, b = tlv_rect(target_tlv)
    scale = scale_of(target_tlv)
    if not is_ae and target_tlv.get('door_type') in ('trial_door', 'hub_door'):
        scale = 1.0 if target_level == 'rupture_farms_return' else 0.5
    x = snap_world(is_ae, scale, l + (r - l) // 2)
    types = RAY_HITS[scale] if is_ae else tuple(t_ for t_ in RAY_HITS[scale] if 'ceiling' not in t_)
    y = raycast(lines, types, x, t, b)
    if y is None:
        return x, (t if is_ae else None), False
    return x, y, True


def segment_hit(lines, types, x0, y0, x1, y1):
    """The nearest hit (x, y) of the segment (x0,y0)-(x1,y1) against lines of those types, or None: what
    Collisions::Raycast finds. A static-only answer: the lines of lifts and trap doors are not in the path json."""
    best = None
    for line in lines:
        if line['line_type'] not in types:
            continue
        ax, ay, bx, by = line['x'], line['y'], line['w'], line['h']
        dx, dy = x1 - x0, y1 - y0
        ex, ey = bx - ax, by - ay
        den = dx * ey - dy * ex
        if den == 0:
            continue
        t = ((ax - x0) * ey - (ay - y0) * ex) / den
        u = ((ax - x0) * dy - (ay - y0) * dx) / den
        if 0 <= t <= 1 and 0 <= u <= 1 and (best is None or t < best[0]):
            best = (t, x0 + t * dx, y0 + t * dy)
    return None if best is None else best[1:]


FLOORS = {1.0: ('floor',), 0.5: ('background_floor',)}
WALLS_OR_FLOORS = {1.0: ('floor', 'wall_left', 'wall_right'), 0.5: ('background_floor', 'background_wall_left', 'background_wall_right')}

# What each type's constructor casts to find its floor (the file:line is the call). (x anchor, ray, mask) by game, with
# the rectangle as left, top, right, bottom (the game's absolute corners). Anchors: 'left', 'left+12', 'mid'.
#   ('down', n): from (x, top) to (x, top + n);  ('diagonal',): from (left, top) to (right, bottom)
SPAWN_RAYS = {
    True: {
        'slig': ('left', ('down', 24), FLOORS),          # AliveLibAE/Slig.cpp:392
        'paramite': ('left+12', ('down', 24), FLOORS),   # AliveLibAE/Paramite.cpp:195
        'greeter': ('mid', ('down', 24), FLOORS),        # AliveLibAE/Greeter.cpp:82
        'crawling_slig': ('mid', ('down', 37), FLOORS),  # AliveLibAE/CrawlingSlig.cpp:150
        'mine': ('mid', ('down', 24), FLOORS),           # relive_lib/GameObjects/Mine.cpp:59
        'mudokon': ('mid', ('diagonal',), FLOORS),       # AliveLibAE/Mudokon.cpp:573
    },
    False: {
        'slig': ('left', ('down', 24), FLOORS),          # AliveLibAO/Slig.cpp:275
        'paramite': ('left', ('down', 24), FLOORS),      # AliveLibAO/Paramite.cpp:129
        'scrab': ('left+12', ('down', 30), FLOORS),      # AliveLibAO/Scrab.cpp:96
        'mudokon': ('mid', ('diagonal',), WALLS_OR_FLOORS),  # AliveLibAO/Mudokon.cpp:296
    },
}
# Types with no spawn raycast of their own that stand on a line, found by falling or by other code: not in the list.
# Flying things (FlyingSlig casts along track lines, AE FlyingSlig.cpp:209) hang or fly by design and are left out too.


def static_spawn(is_ae, tlv_type, rect, scale, lines):
    """(x, y) the type's own spawn ray finds in the static lines, (x, None) for a miss, or None if the type has no such ray."""
    spec = SPAWN_RAYS[is_ae].get(tlv_type)
    if not spec:
        return None
    anchor, ray, masks = spec
    left, top, right, bottom = rect
    x = {'left': left, 'left+12': left + 12, 'mid': (left + right) // 2}[anchor]
    if ray[0] == 'down':
        hit = segment_hit(lines, masks[scale], x, top, x, top + ray[1])
    else:
        hit = segment_hit(lines, masks[scale], left, top, right, bottom)
    return (x, None) if hit is None else (x, hit[1])
