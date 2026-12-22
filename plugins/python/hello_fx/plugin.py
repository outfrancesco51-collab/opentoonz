"""hello_fx -- smallest useful OpenToonz Next Python package.

Registers one action, one FX (a cel-shadow fragment shader) and one
palette through tools/plugin_api.py.  Copy this folder, rename it, edit
manifest.json, and you have a package:

    python3 tools/package_manager.py validate plugins/python/hello_fx
    python3 tools/package_manager.py install plugins/python/hello_fx --enable
    python3 tools/package_manager.py run hello_fx
"""

# 1990 cel palette: warm paper white, ink, two flat cel tones + shadow tone.
CEL_1990 = ["#f2ead8", "#1c1a17", "#d94f3d", "#3d6e8f", "#7a6a8f", "#8f8578"]


def register(ctx):
    """Called by the host when the package is enabled and loaded."""

    @ctx.register_action("hello_fx.say_hello", label="Hello FX: say hello")
    def say_hello(name="animator"):
        return f"hello, {name} -- cel shadow FX is registered"

    ctx.register_fx(
        "hello_fx.cel_shadow",
        shader="shaders/cel_shadow.frag",
        label="Hello FX: cel shadow",
        uniforms={"u_shadow_strength": 0.35, "u_shadow_angle": 0.785},
    )

    ctx.register_palette("hello_fx.cel_1990", colors=CEL_1990,
                         label="Hello FX: 1990 cel palette")


if __name__ == "__main__":
    # Standalone smoke run (this is what `package_manager.py run` executes
    # under the declared sandbox).  Import the API the way the host does.
    import sys
    from pathlib import Path

    sys.path.insert(0, str(Path(__file__).resolve().parents[3] / "tools"))
    from plugin_api import PluginContext, Registry  # noqa: E402

    registry = Registry()
    register(PluginContext(registry, "hello_fx",
                           package_root=Path(__file__).resolve().parent))
    print(registry.invoke_action("hello_fx.say_hello"))
    print("registered:", registry.summary())
