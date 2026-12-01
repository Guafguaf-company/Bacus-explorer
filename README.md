# 🐢 Bacus Explorer

<p align="center">
  <img src="https://img.shields.io/badge/Guafguaf_Company-Official-238636?style=for-the-badge" alt="Guafguaf Company">
  <img src="https://img.shields.io/badge/License-MPL--2.0-blue?style=for-the-badge" alt="MPL 2.0">
  <img src="https://img.shields.io/badge/Language-C%2B%2B20-00599C?style=flat-square&logo=cplusplus" alt="C++20">
</p>

<p align="center">
  <img src="https://img.shields.io/badge/Engine-WebKitGTK%204.1-2A6DB2?style=flat-square" alt="WebKitGTK 4.1">
  <img src="https://img.shields.io/badge/Platform-Linux-FCC624?style=flat-square&logo=linux&logoColor=black" alt="Linux">
  <img src="https://img.shields.io/badge/Status-1.0%20RC1-orange?style=flat-square" alt="Release Candidate">
  <img src="https://img.shields.io/github/stars/Guafguaf-company/bacus-explorer?style=flat-square&label=Stars" alt="GitHub Stars">
  <img src="https://img.shields.io/github/issues/Guafguaf-company/bacus-explorer?style=flat-square&label=Issues" alt="GitHub Issues">
</p>

<p align="center">
  <strong>Un navegador independiente. Un ecosistema abierto. Una experiencia segura.</strong>
</p>

---

## 🌐 ¿Qué es Bacus Explorer?

**Bacus Explorer** es un navegador web de código abierto desarrollado por **Guafguaf Company**.

Busca ofrecer una experiencia de navegación moderna, compatible, ligera y segura, prestando especial atención a la privacidad, el rendimiento y la estabilidad.

El proyecto está desarrollado en C++20 y utiliza **WebKitGTK 4.1** como motor de navegación en su implementación actual para Linux.

No utiliza Chromium Embedded Framework (CEF).

## 🎯 Objetivos

- 🌍 Compatibilidad con páginas web modernas.
- ⚡ Rendimiento adaptable a equipos modestos y potentes.
- 🔒 Seguridad como prioridad.
- 🛡️ Protección de navegación y gestión de permisos.
- 🎬 Compatibilidad con vídeo, audio y multimedia.
- 🧩 Arquitectura modular y mantenible.
- 🔄 Actualizaciones y mantenimiento de dependencias.
- 🔐 Protección de datos y credenciales.

## ⚙️ Tecnologías

| Tecnología | Función |
|---|---|
| C++20 | Lenguaje principal |
| WebKitGTK 4.1 | Motor de navegación |
| GTK 3 | Interfaz gráfica |
| libsoup 3 | Dependencia de comunicaciones |
| JSON-GLib | Manejo de datos JSON |
| CMake | Sistema de compilación |
| GitHub Actions | Integración continua |

## 🏗️ Arquitectura actual

La implementación actual está organizada de la siguiente manera:

```text
bacus-explorer/
├── pc/
│   ├── linux/
│   │   └── app/
│   │       ├── main.cpp
│   │       ├── browser_window.cpp
│   │       ├── internal_pages.cpp
│   │       ├── preferences.cpp
│   │       ├── command_line.cpp
│   │       ├── downloads_window.cpp
│   │       └── bacus_location.cpp
│   └── common/
│       └── core/
├── tests/
├── packaging/
│   └── linux/
├── debian/
├── .github/
│   └── workflows/
├── CMakeLists.txt
├── LICENSE
└── README.md
```

Esta estructura representa la organización actual del código, no una arquitectura futura hipotética.

## 🛡️ Bacus Protection

Bacus Protection es el conjunto de mecanismos de protección integrados en el navegador.

El proyecto prioriza:

1. Verificación estricta de certificados TLS.
2. Gestión explícita de permisos.
3. Protección de la navegación.
4. Gestión segura de descargas.
5. Separación del estado de las pestañas.
6. Mantenimiento de dependencias y correcciones de seguridad.

Las capacidades deben documentarse según su implementación y pruebas reales. No se consideran implementadas funciones que todavía estén en desarrollo.

## 🔑 Bacus Vault

Bacus Vault es una funcionalidad prevista para el ecosistema de Bacus Explorer.

Entre sus objetivos se encuentran:

- Generación segura de contraseñas.
- Almacenamiento cifrado.
- Notas seguras.
- Auditoría de contraseñas.
- Protección de credenciales.
- Compatibilidad futura con passkeys.

## 💻 Plataformas

| Plataforma | Estado |
|---|---|
| Linux | Plataforma actual |
| Windows | Objetivo futuro |
| macOS | Objetivo futuro |
| BSD | Objetivo futuro |
| Otras plataformas | Investigación futura |

La implementación y las dependencias actuales están orientadas a Linux. La compatibilidad con otras plataformas requiere sus correspondientes adaptaciones.

## 🔨 Compilación en Linux

Dependencias de desarrollo:

```bash
sudo apt install build-essential cmake pkg-config \
  libgtk-3-dev libwebkit2gtk-4.1-dev \
  libsoup-3.0-dev libjson-glib-dev
```

Configurar el proyecto:

```bash
cmake -S . -B build/linux -DCMAKE_BUILD_TYPE=Release
```

Compilar:

```bash
cmake --build build/linux -j2
```

## 🗺️ Hoja de ruta

La hoja de ruta contempla:

- [x] Integración del motor WebKitGTK 4.1.
- [x] Ventana principal y navegación.
- [x] Gestión de pestañas.
- [x] Preferencias y persistencia de sesiones.
- [x] Integración inicial de Bacus Protection.
- [x] Compilación y empaquetado para Linux.
- [ ] Bacus Vault.
- [ ] Mejoras del gestor de descargas.
- [ ] Historial de navegación.
- [ ] Menú principal y mejoras de interfaz.
- [ ] Ampliación de las pruebas de seguridad.
- [ ] Adaptaciones para otras plataformas.

## 📦 Licencia

Bacus Explorer utiliza **Mozilla Public License 2.0 (MPL-2.0)**.

Consulta el archivo `LICENSE` para conocer las condiciones de distribución y modificación.

Los componentes externos mantienen sus respectivas licencias.

## 🏢 Guafguaf Company

Bacus Explorer forma parte del ecosistema tecnológico de **Guafguaf Company**.

Nuestro objetivo es desarrollar software abierto, independiente, mantenible y accesible.

---

<p align="center">
  🐢 <strong>Bacus Explorer — Built by Guafguaf Company</strong>
</p>

<p align="center">
  <em>Explora libremente. Navega con seguridad.</em>
</p>
