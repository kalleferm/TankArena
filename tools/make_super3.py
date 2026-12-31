#!/usr/bin/env python3
"""Make MAPS/SUPER3.MAP from MAPS/SUPER.MAP.

SUPER3 is for the two player versus computer game: both players drive a
normal tank through the supermarket and the enemy is one shopping cart,
the "super cart" (tank 24 in src/data/tanks.c), driven by the computer.
The mission is completed when the cart is destroyed and failed when both
tanks are lost.

There is nothing to buy this time: the products and the goals of the
shopping mission are left out, and so are the other carts.

The supermarket is nine times as big as the original: the map is laid
down nine times, three by three, and the walls and shelves where the
parts meet are taken away, which gives wide aisles between them. The
players start in the bottom right part, and so does the cart, in the
far corner of that part.

See make_super2.py for the layout of a map file.
"""

import os
import struct

HERE = os.path.dirname(os.path.abspath(__file__))
MAPS = os.path.join(HERE, '..', 'MAPS')

HEADER = 84
TANK_TYPE, GOAL_TYPE, PRODUCT_TYPE = 0, 15, 19
SHOPPING_CART, SUPER_CART, STANDARD_TANK = 22, 23, 0
MAPT_SINGLEORDUAL = 4

# Places in a stored object
THIS, TYPE, X, Y, GC = 4, 48, 52, 56, 68
FX, FY = 72, 76             # the position once more, as floating point numbers
TANK_NUM, FIRE_DELAY, ID, NUM, COMPUTER = 88, 204, 352, 356, 360
ATTACK_AT, ATTACK_TANKS, ATTACK_GOALS = 192, 196, 200
ACTIVE, ACTIVATION_RADIUS, STAY_ACTIVE = 220, 224, 228
WAY_TYPE, WAY_CURRENT, WAY_POINTS = 264, 268, 272     # 10 points, x and y
ARMOR, WEAPON, AMMO, POWER = 412, 436, 452, 516      # ammo and power: 12 numbers

# The players: the standard tank, with its normal armor
PLAYER_ARMOR = 30

# Pixels between the two players at the start (a tank is 33 wide)
PLAYER_DISTANCE = 50

# How many times the original map is repeated in each direction
REPEAT = 3

# In which copy of the map the enemy starts, counted from 0 (top left).
# It starts in the same copy as the players, in the far corner of it.
BOSS_COPY = 2
BLOCK = 33                  # pixels in a block of the map
PLAYER_AMMO = [30, 1500, 0, 7, 3, 3, 2, 5, 5, 1, 1, 1]
PLAYER_POWER = [10, 1, 1, 7, 10, 0, 0, 1, 1, 0, 0, 0]

# The enemy cart. It fires its cannon about 8 times a second; each shell
# does less damage than a normal one (10), or nobody would survive it.
BOSS_ARMOR = 400
BOSS_FIRE_DELAY = 6         # 1/100 seconds between two shots
BOSS_AMMO = [9999, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0]
BOSS_POWER = [2, 1, 1, 7, 10, 0, 0, 1, 1, 0, 0, 0]

BRIEFING = """The supermarket is closed for the public.

One shopping cart has gone completely
mad. It fires at everything that moves
and it does not seem to run out of
ammunition.

Go in with two tanks and stop it.

It will come looking for you. The cart
takes a lot of hits before it gives up,
and it fires a lot faster than you do. Use the shelves for cover
and attack it from two sides.

The mission fails when both tanks
are lost.
"""

COMPLETED = """The cart has been stopped!

The supermarket will open again
tomorrow. Most of it, anyway.
"""

FAILED = """Both tanks lost against a shopping cart.

We will not tell anybody.
"""


def get(o, place):
    return struct.unpack_from('<i', o, place)[0]


def put(o, place, *values):
    struct.pack_into('<%di' % len(values), o, place, *values)


def bigger_map(header, the_map):
    """Repeat the map REPEAT times in both directions.

    The map is three layers of 16 bit picture numbers (the floor and two
    layers of structures, -1 is nothing) and four layers of bytes.
    Returns the new map and the size of the original in blocks.
    """
    sx, sy = struct.unpack_from('<2i', header, 44)
    n = sx * sy
    nx, ny = sx * REPEAT, sy * REPEAT

    layers, p = [], 0

    for width in (2, 2, 2, 1, 1, 1, 1):
        layers.append((width, the_map[p:p + n * width]))
        p += n * width

    out = []

    for number, (width, layer) in enumerate(layers):
        new = bytearray()

        for y in range(ny):
            row = layer[(y % sy) * sx * width:(y % sy + 1) * sx * width]

            for x in range(REPEAT):
                new += row

        # Open up the structures where the copies meet
        if number in (1, 2):
            for y in range(ny):
                for x in range(nx):
                    seam_x = 0 < x < nx - 1 and x % sx in (0, sx - 1)
                    seam_y = 0 < y < ny - 1 and y % sy in (0, sy - 1)

                    if seam_x or seam_y:
                        struct.pack_into('<h', new, (x + y * nx) * 2, -1)

        out.append(bytes(new))

    struct.pack_into('<2i', header, 44, nx, ny)

    return b''.join(out), sx, sy


def move(o, x, y):
    """Put an object somewhere. The position is stored twice, the tanks
    work with the floating point one."""
    put(o, X, x, y)
    struct.pack_into('<2f', o, FX, x, y)


def main():
    data = open(os.path.join(MAPS, 'SUPER.MAP'), 'rb').read()
    header = bytearray(data[:HEADER])

    if struct.unpack_from('<h', header, 82)[0]:             # locked
        for i in range(0, HEADER, 4):
            struct.pack_into('<I', header, i, struct.unpack_from('<I', header, i)[0] ^ 0x34312e33)

    text = list(struct.unpack_from('<4i', header, 52))
    size = struct.unpack_from('<h', header, 78)[0]

    the_map, sx, sy = bigger_map(header, data[HEADER:text[0]])
    texts = [t.encode('latin-1') for t in (BRIEFING, COMPLETED, FAILED)]

    player, carts = None, []

    for p in range(text[3], len(data) - size + 1, size):
        o = bytearray(data[p:p + size])

        if get(o, TYPE) == TANK_TYPE and get(o, TANK_NUM) == SHOPPING_CART:
            if get(o, COMPUTER):
                carts.append(o)
            else:
                player = o

    def far(o):
        return (get(o, X) - get(player, X)) ** 2 + (get(o, Y) - get(player, Y)) ** 2

    carts.sort(key=far)

    # Player 2 starts next to player 1, on the open floor to the left of
    # it. The enemy is the cart that was furthest away.
    second = bytearray(player)
    move(second, get(player, X) - PLAYER_DISTANCE, get(player, Y))
    put(second, THIS, get(carts[0], THIS))

    # The players go to the last copy of the map (bottom right)
    for o in (player, second):
        move(o, get(o, X) + (REPEAT - 1) * sx * BLOCK, get(o, Y) + (REPEAT - 1) * sy * BLOCK)

    for number, o in ((1, player), (2, second)):
        put(o, TANK_NUM, STANDARD_TANK)
        put(o, ID, number)
        put(o, ARMOR, PLAYER_ARMOR)
        put(o, WEAPON, 0)
        put(o, AMMO, *PLAYER_AMMO)
        put(o, POWER, *PLAYER_POWER)

    boss = carts[-1]
    move(boss, get(boss, X) + BOSS_COPY * sx * BLOCK, get(boss, Y) + BOSS_COPY * sy * BLOCK)
    put(boss, TANK_NUM, SUPER_CART)
    put(boss, GC, 100)                                      # destroying it completes the mission
    put(boss, ARMOR, BOSS_ARMOR)
    put(boss, FIRE_DELAY, BOSS_FIRE_DELAY)

    # The shoppers of the original drive around a fixed route. Take the
    # route away, then the computer goes after the tanks, wherever they
    # are, and starts firing from some distance.
    put(boss, WAY_TYPE, 0, 0)
    put(boss, WAY_POINTS, *([-1, -1] * 10))
    put(boss, ATTACK_AT, 150, 100, 0)
    put(boss, ACTIVE, 1, 3000, 1)
    put(boss, WEAPON, 0)
    put(boss, AMMO, *BOSS_AMMO)
    put(boss, POWER, *BOSS_POWER)

    objects = [bytes(player), bytes(second), bytes(boss)]

    def name(s):
        return s.encode('latin-1').ljust(22, b'\0')

    header[0:22] = name('SUPER3')
    header[22:44] = name('SUPER3')
    header[74] = MAPT_SINGLEORDUAL
    struct.pack_into('<h', header, 82, 0)                   # not locked

    p = HEADER + len(the_map)

    for i in range(3):
        text[i] = p
        p += len(texts[i])

    text[3] = p
    struct.pack_into('<4i', header, 52, *text)

    out = os.path.join(MAPS, 'SUPER3.MAP')
    open(out, 'wb').write(bytes(header) + the_map + b''.join(texts) + b''.join(objects))

    print('%s: players at %d,%d and %d,%d, enemy cart at %d,%d' %
          (os.path.normpath(out), get(player, X), get(player, Y), get(second, X), get(second, Y), get(boss, X), get(boss, Y)))


if __name__ == '__main__':
    main()
