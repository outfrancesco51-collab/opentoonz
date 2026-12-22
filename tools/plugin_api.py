#!/usr/bin/env python3
"""OpenToonz Next -- Python plugin API (Krita-style, host-side).

A plugin is a plain Python module exposing ``register(ctx)``.  Inside it the
plugin declares what it contributes through the context it is handed::

    def register(ctx):
        @ctx.register_action("hello.say", label="Say hello")
        def say():
            return "hello"

        ctx.register_fx("hello.cel_shadow", shader="shaders/cel_shadow.frag",
                        uniforms={"u_shadow_strength": 0.35})
        ctx.register_palette("hello.palette", colors=["#1a1a2e", "#e8e3d3"])

Trust model (read this): loading a plugin through this API runs its code
*in the host process*.  That is exactly how Krita/Blender-style Python
plugins work and it means only enabled, user-installed packages should ever
be loaded this way.  For an untrusted first run use
``package_manager.py run`` instead, which executes the entry point in a
subprocess with a timeout and a declared no-network sandbox (see
docs/PACKAGE_MANAGER.md for what that sandbox does and does not enforce).

Standard library only.  API version: see ``API_VERSION``; a package manifest
declares the ``api_version`` it targets and the package manager refuses a
major-version mismatch.
"""

from __future__ import annotations

import re
from dataclasses import dataclass, field
from pathlib import Path
from typing import Any, Callable

API_VERSION = "1.0"

_ID_RE = re.compile(r"^[a-z0-9][a-z0-9_.-]*$")
_HEX_RE = re.compile(r"^#[0-9a-fA-F]{6}([0-9a-fA-F]{2})?$")


class PluginError(Exception):
    """Raised for invalid or conflicting plugin registrations."""


def _check_id(kind: str, ident: str) -> str:
    if not isinstance(ident, str) or not _ID_RE.match(ident):
        raise PluginError(
            f"invalid {kind} id {ident!r}: lowercase letters, digits, "
            "'_', '.' and '-' only, starting with a letter or digit"
        )
    return ident


@dataclass(frozen=True)
class Action:
    id: str
    label: str
    callback: Callable[..., Any]
    plugin: str = ""


@dataclass(frozen=True)
class FxDefinition:
    id: str
    label: str
    shader: str  # path relative to the package root
    uniforms: dict[str, float] = field(default_factory=dict)
    plugin: str = ""


@dataclass(frozen=True)
class Palette:
    id: str
    label: str
    colors: tuple[str, ...]
    plugin: str = ""


class Registry:
    """Everything the loaded plugins have contributed, by id."""

    def __init__(self) -> None:
        self.actions: dict[str, Action] = {}
        self.fx: dict[str, FxDefinition] = {}
        self.palettes: dict[str, Palette] = {}

    # -- registration (called via PluginContext, not directly) ----------
    def _add(self, table: dict, kind: str, item: Any) -> Any:
        if item.id in table:
            raise PluginError(
                f"duplicate {kind} id {item.id!r} "
                f"(already registered by {table[item.id].plugin or 'host'})"
            )
        table[item.id] = item
        return item

    # -- queries ---------------------------------------------------------
    def list_actions(self) -> list[Action]:
        return [self.actions[k] for k in sorted(self.actions)]

    def list_fx(self) -> list[FxDefinition]:
        return [self.fx[k] for k in sorted(self.fx)]

    def list_palettes(self) -> list[Palette]:
        return [self.palettes[k] for k in sorted(self.palettes)]

    def invoke_action(self, action_id: str, *args: Any, **kwargs: Any) -> Any:
        try:
            action = self.actions[action_id]
        except KeyError:
            raise PluginError(f"unknown action {action_id!r}") from None
        return action.callback(*args, **kwargs)

    def unregister_plugin(self, plugin_name: str) -> int:
        """Drop everything one plugin contributed. Returns removal count."""
        removed = 0
        for table in (self.actions, self.fx, self.palettes):
            for key in [k for k, v in table.items() if v.plugin == plugin_name]:
                del table[key]
                removed += 1
        return removed

    def summary(self) -> dict[str, list[str]]:
        return {
            "actions": sorted(self.actions),
            "fx": sorted(self.fx),
            "palettes": sorted(self.palettes),
        }


class PluginContext:
    """The handle handed to a plugin's ``register(ctx)`` function."""

    def __init__(self, registry: Registry, plugin_name: str,
                 package_root: str | Path | None = None) -> None:
        self.registry = registry
        self.plugin_name = plugin_name
        self.package_root = Path(package_root) if package_root else None
        self.api_version = API_VERSION

    # -- actions ---------------------------------------------------------
    def register_action(self, action_id: str, label: str | None = None):
        """Decorator: ``@ctx.register_action("pkg.do_thing", label="...")``."""
        _check_id("action", action_id)

        def decorator(fn: Callable[..., Any]) -> Callable[..., Any]:
            if not callable(fn):
                raise PluginError(f"action {action_id!r} callback is not callable")
            self.registry._add(self.registry.actions, "action", Action(
                id=action_id, label=label or action_id, callback=fn,
                plugin=self.plugin_name))
            return fn

        return decorator

    # -- fx --------------------------------------------------------------
    def register_fx(self, fx_id: str, shader: str, label: str | None = None,
                    uniforms: dict[str, float] | None = None) -> FxDefinition:
        _check_id("fx", fx_id)
        if not isinstance(shader, str) or not shader:
            raise PluginError(f"fx {fx_id!r}: shader path is required")
        # A shader must stay inside the package: no absolute paths, no "..".
        parts = Path(shader).parts
        if Path(shader).is_absolute() or ".." in parts:
            raise PluginError(
                f"fx {fx_id!r}: shader {shader!r} must be a package-relative path")
        if self.package_root is not None and not (self.package_root / shader).is_file():
            raise PluginError(
                f"fx {fx_id!r}: shader file not found: {self.package_root / shader}")
        clean: dict[str, float] = {}
        for name, value in (uniforms or {}).items():
            if not isinstance(name, str) or not name:
                raise PluginError(f"fx {fx_id!r}: bad uniform name {name!r}")
            try:
                clean[name] = float(value)
            except (TypeError, ValueError):
                raise PluginError(
                    f"fx {fx_id!r}: uniform {name!r} is not a number") from None
        return self.registry._add(self.registry.fx, "fx", FxDefinition(
            id=fx_id, label=label or fx_id, shader=shader, uniforms=clean,
            plugin=self.plugin_name))

    # -- palettes ----------------------------------------------------------
    def register_palette(self, palette_id: str, colors: list[str],
                         label: str | None = None) -> Palette:
        _check_id("palette", palette_id)
        if not colors:
            raise PluginError(f"palette {palette_id!r}: at least one color required")
        for color in colors:
            if not isinstance(color, str) or not _HEX_RE.match(color):
                raise PluginError(
                    f"palette {palette_id!r}: bad color {color!r} "
                    "(expected #RRGGBB or #RRGGBBAA)")
        return self.registry._add(self.registry.palettes, "palette", Palette(
            id=palette_id, label=label or palette_id,
            colors=tuple(c.lower() for c in colors), plugin=self.plugin_name))
