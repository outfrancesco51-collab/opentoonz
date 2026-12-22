# hello_fx

Minimal example OpenToonz Next package: one action
(`hello_fx.say_hello`), one FX (`hello_fx.cel_shadow`, GLSL in
`shaders/cel_shadow.frag`) and one palette (`hello_fx.cel_1990`).

```sh
python3 tools/package_manager.py validate plugins/python/hello_fx
python3 tools/package_manager.py install  plugins/python/hello_fx --enable
python3 tools/package_manager.py info     hello_fx
python3 tools/package_manager.py run      hello_fx   # sandboxed smoke run
python3 tools/package_manager.py disable  hello_fx
python3 tools/package_manager.py remove   hello_fx
```

See `docs/PACKAGE_MANAGER.md` for the manifest format and trust model.
