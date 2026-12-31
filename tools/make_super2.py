#!/usr/bin/env python3
"""Make MAPS/SUPER2.MAP from MAPS/SUPER.MAP.

SUPER2 is the supermarket with only one shopping cart in it, the one of
the player, and that cart is the "super cart" (tank 24 in
src/data/tanks.c): every weapon, extreme fire rate and fire power.

A map file is: an 84 byte header (xor-ed when the map is locked), the
map itself, three texts (briefing, mission completed, mission failed)
and then the objects in the 32 bit layout described in src/port/mapobj.c.
"""

import os
import struct

HERE = os.path.dirname(os.path.abspath(__file__))
MAPS = os.path.join(HERE, '..', 'MAPS')

HEADER = 84
TANK_TYPE = 0
SHOPPING_CART = 22          # tank_num, counted from 0
SUPER_CART = 23

# Places in a stored object
TYPE, TANK_NUM, COMPUTER = 48, 88, 352 + 8
AMMO, POWER = 452, 516      # 12 numbers each

# The same numbers as the super cart in src/data/tanks.c
SUPER_AMMO = [9999, 9999, 0, 9999, 9999, 9999, 99, 9999, 9999, 99, 99, 99]
SUPER_POWER = [100, 12, 12, 70, 100, 100, 0, 10, 10, 0, 0, 0]

BRIEFING = """Closing time again. But this time the
supermarket is all yours!

No other customers, and somebody left
a rather special shopping cart at the
entrance. It has every weapon there is
and it does not know how to stop firing.

You still have 3 minutes to get your
shopping done:

* 4 Apples
* 1 Pack of toilet paper
* 2 Bottles of cola
* 3 Onions
* 1 Bag of M&M's
* 1 Pack of cigarettes
* 1 Sausage
* 1 Crate of beer
* 2 Packs cookies
* 1 Pack of washing powder
* 2 Choclate bars
* 1 Bottle of wine

Try not to shoot what you came for.
"""


def main():
    data = open(os.path.join(MAPS, 'SUPER.MAP'), 'rb').read()
    header = bytearray(data[:HEADER])

    if struct.unpack_from('<h', header, 82)[0]:             # locked
        for i in range(0, HEADER, 4):
            struct.pack_into('<I', header, i, struct.unpack_from('<I', header, i)[0] ^ 0x34312e33)

    text = list(struct.unpack_from('<4i', header, 52))
    size = struct.unpack_from('<h', header, 78)[0]

    the_map = data[HEADER:text[0]]
    texts = [BRIEFING.encode('latin-1'), data[text[1]:text[2]], data[text[2]:text[3]]]

    objects = []

    for p in range(text[3], len(data) - size + 1, size):
        o = bytearray(data[p:p + size])

        if struct.unpack_from('<i', o, TYPE)[0] == TANK_TYPE and \
           struct.unpack_from('<i', o, TANK_NUM)[0] == SHOPPING_CART:
            if struct.unpack_from('<i', o, COMPUTER)[0]:
                continue                                    # the other customers

            struct.pack_into('<i', o, TANK_NUM, SUPER_CART)
            struct.pack_into('<12i', o, AMMO, *SUPER_AMMO)
            struct.pack_into('<12i', o, POWER, *SUPER_POWER)

        objects.append(bytes(o))

    def name(s):
        return s.encode('latin-1').ljust(22, b'\0')

    header[0:22] = name('SUPER2')
    header[22:44] = name('SUPER2')
    struct.pack_into('<h', header, 82, 0)                   # not locked

    p = HEADER + len(the_map)

    for i in range(3):
        text[i] = p
        p += len(texts[i])

    text[3] = p
    struct.pack_into('<4i', header, 52, *text)

    out = os.path.join(MAPS, 'SUPER2.MAP')
    open(out, 'wb').write(bytes(header) + the_map + b''.join(texts) + b''.join(objects))

    print('%s: %d objects' % (os.path.normpath(out), len(objects)))


if __name__ == '__main__':
    main()
