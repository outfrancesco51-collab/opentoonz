#include "register_types.h"

#include "opentoonz_canvas.h"
#include "opentoonz_player.h"
#include "opentoonz_xsheet.h"

#include <gdextension_interface.h>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/defs.hpp>
#include <godot_cpp/godot.hpp>

using namespace godot;

void initialize_opentoonz_module(ModuleInitializationLevel p_level) {
  if (p_level != MODULE_INITIALIZATION_LEVEL_SCENE) return;
  ClassDB::register_class<OpenToonzXsheet>();
  ClassDB::register_class<OpenToonzPlayer>();
  ClassDB::register_class<OpenToonzCanvas>();
}

void uninitialize_opentoonz_module(ModuleInitializationLevel p_level) {
  if (p_level != MODULE_INITIALIZATION_LEVEL_SCENE) return;
}

extern "C" {
// Entry point named by opentoonz.gdextension (entry_symbol).
GDExtensionBool GDE_EXPORT
opentoonz_library_init(GDExtensionInterfaceGetProcAddress p_get_proc_address,
                       GDExtensionClassLibraryPtr p_library,
                       GDExtensionInitialization *r_initialization) {
  godot::GDExtensionBinding::InitObject init_obj(p_get_proc_address, p_library,
                                                 r_initialization);
  init_obj.register_initializer(initialize_opentoonz_module);
  init_obj.register_terminator(uninitialize_opentoonz_module);
  init_obj.set_minimum_library_initialization_level(
      MODULE_INITIALIZATION_LEVEL_SCENE);
  return init_obj.init();
}
}
