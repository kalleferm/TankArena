#!/usr/bin/env python3
"""Make phone_page.c (the controller page as a C string) from phone.html."""

import os

here = os.path.dirname(os.path.abspath(__file__))
src = open(os.path.join(here, 'phone.html'), encoding='utf-8').read()

out = ['/* The page for the phone controller, made from phone.html. Do not edit,\n'
       '   change phone.html and run: python3 src/port/make_phone_page.py\n*/\n\n'
       'const char phone_page[] =\n']

for line in src.split('\n'):
    out.append('  "' + line.replace('\\', '\\\\').replace('"', '\\"') + '\\n"\n')

out.append(';\n')

open(os.path.join(here, 'phone_page.c'), 'w').write(''.join(out))
