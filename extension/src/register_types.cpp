#include <gdextension_interface.h>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/godot.hpp>

#include "fdtd_sim.h"

using namespace godot;

static void initialize_module(ModuleInitializationLevel level) {
    if (level != MODULE_INITIALIZATION_LEVEL_SCENE) return;
    GDREGISTER_CLASS(FdtdSim);
}

static void uninitialize_module(ModuleInitializationLevel level) {}

extern "C" {
GDExtensionBool GDE_EXPORT fdtd_library_init(GDExtensionInterfaceGetProcAddress get_proc_address,
                                             GDExtensionClassLibraryPtr library,
                                             GDExtensionInitialization* initialization) {
    GDExtensionBinding::InitObject init(get_proc_address, library, initialization);
    init.register_initializer(initialize_module);
    init.register_terminator(uninitialize_module);
    init.set_minimum_library_initialization_level(MODULE_INITIALIZATION_LEVEL_SCENE);
    return init.init();
}
}
