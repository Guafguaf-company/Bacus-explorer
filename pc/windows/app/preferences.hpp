#pragma once

#include <string>

namespace bacus::app {

// Lee una preferencia de un grupo y una clave.
// Devuelve fallback si el archivo, grupo o clave no existen.
std::string get_preference(
    const char* group,
    const char* key,
    const char* fallback
);

// Lee una preferencia booleana.
bool get_boolean_preference(
    const char* group,
    const char* key,
    bool fallback
);

// Guarda una preferencia de texto.
bool set_preference(
    const char* group,
    const char* key,
    const std::string& value
);

// Guarda una preferencia booleana.
bool set_boolean_preference(
    const char* group,
    const char* key,
    bool value
);

// Ruta completa del archivo preferences.ini.
std::wstring preferences_file_path();

} // namespace bacus::app
