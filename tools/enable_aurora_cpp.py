#!/usr/bin/env python3
"""Enable freestanding C++ translation units in the AuroraOS C SDK builder.

The first OFF engine modules deliberately avoid the C++ standard library and
runtime features. They can call AuroraOS's C API and expose C ABI entry points.
"""
from pathlib import Path

p = Path("sdk/aurcc.py")
s = p.read_text(encoding="utf-8")

if 'CXX = "arm-none-eabi-g++"' not in s:
    s = s.replace('CC = "arm-none-eabi-gcc"\n', 'CC = "arm-none-eabi-gcc"\nCXX = "arm-none-eabi-g++"\n')
if 'find_tool(CXX)' not in s:
    s = s.replace('    find_tool(CC)\n    find_tool(OBJCOPY)\n', '    find_tool(CC)\n    find_tool(CXX)\n    find_tool(OBJCOPY)\n')
old = 'found = sorted([*p.rglob("*.c"), *p.rglob("*.s")])'
new = 'found = sorted([*p.rglob("*.c"), *p.rglob("*.cpp"), *p.rglob("*.s")])'
if old in s:
    s = s.replace(old, new)
old = '        run([CC, *flags, "-c", src, "-o", obj], verbose)'
new = '''        compiler = CXX if Path(src).suffix == ".cpp" else CC
        if compiler == CXX:
            flags = flags + ["-fno-exceptions", "-fno-rtti", "-fno-use-cxa-atexit"]
        run([compiler, *flags, "-c", src, "-o", obj], verbose)'''
if old in s:
    s = s.replace(old, new)
else:
    raise SystemExit("Could not find compile_all compiler invocation; refusing partial patch")
old = 'LIBS = ["-Wl,--start-group", "-lc", "-lm", "-lgcc", "-Wl,--end-group"]'
new = 'LIBS = ["-Wl,--start-group", "-lstdc++", "-lsupc++", "-lc", "-lm", "-lgcc", "-Wl,--end-group"]'
if old in s:
    s = s.replace(old, new)
elif new not in s:
    raise SystemExit("Could not find SDK link library list; refusing partial C++ runtime patch")

if new not in s or 'p.rglob("*.cpp")' not in s or 'CXX = "arm-none-eabi-g++"' not in s:
    raise SystemExit("C++ builder patch did not apply completely")
p.write_text(s, encoding="utf-8")
