# ==================================================
# BACUS EXPLORER - INTERACTIVE BUILD SYSTEM
# Guafguaf Company
# ==================================================

BUILD_DIR ?= build/linux
CMAKE ?= cmake
CTEST ?= ctest
JOBS ?= 2
EXECUTABLE := $(BUILD_DIR)/bacus-explorer

.PHONY: all menu configure build test run clean rebuild package install help

all: menu

menu:
	@set -eu; \
	pc_menu() { \
		while true; do \
			echo ""; \
			echo "========== BACUS EXPLORER / PC =========="; \
			echo "1) Linux"; \
			echo "2) Windows (pendiente)"; \
			echo "3) macOS (pendiente)"; \
			echo "4) BSD (pendiente)"; \
			echo "0) Volver"; \
			printf "Seleccioná una plataforma: "; read -r choice; \
			case "$$choice" in \
				1) linux_menu ;; \
				2) echo "Windows: backend pendiente." ;; \
				3) echo "macOS: backend pendiente." ;; \
				4) echo "BSD: backend pendiente." ;; \
				0) break ;; \
				*) echo "Opción no válida." ;; \
			esac; \
		done; \
	}; \
	linux_menu() { \
		while true; do \
			echo ""; \
			echo "========== BACUS EXPLORER / LINUX =========="; \
			echo "1) Configurar"; \
			echo "2) Compilar"; \
			echo "3) Ejecutar"; \
			echo "4) Tests"; \
			echo "5) Limpiar"; \
			echo "6) Recompilar"; \
			echo "0) Volver"; \
			printf "Seleccioná una tarea: "; read -r choice; \
			case "$$choice" in \
				1) $(MAKE) configure ;; \
				2) $(MAKE) build ;; \
				3) $(MAKE) run ;; \
				4) $(MAKE) test ;; \
				5) $(MAKE) clean ;; \
				6) $(MAKE) rebuild ;; \
				0) break ;; \
				*) echo "Opción no válida." ;; \
			esac; \
		done; \
	}; \
	ios_menu() { \
		while true; do \
			echo ""; \
			echo "========== BACUS EXPLORER / iOS =========="; \
			echo "1) Jailbreak - Theos (desarrollo actual)"; \
			echo "2) Sin jailbreak (etapa comercial futura)"; \
			echo "0) Volver"; \
			printf "Seleccioná una modalidad: "; read -r choice; \
			case "$$choice" in \
				1) echo "iOS Jailbreak: integración Theos pendiente de preparar." ;; \
				2) echo "iOS sin jailbreak: planificado para la etapa comercial." ;; \
				0) break ;; \
				*) echo "Opción no válida." ;; \
			esac; \
		done; \
	}; \
	while true; do \
		echo ""; \
		echo "========================================"; \
		echo "          BACUS EXPLORER"; \
		echo "          Guafguaf Company"; \
		echo "========================================"; \
		echo "1) PC"; \
		echo "2) Android (pendiente)"; \
		echo "3) iOS (pendiente)"; \
		echo "4) Tests"; \
		echo "0) Salir"; \
		printf "Seleccioná una opción: "; read -r choice; \
		case "$$choice" in \
			1) pc_menu ;; \
			2) echo "Android: sistema de compilación pendiente." ;; \
			3) ios_menu ;; \
			4) $(MAKE) test ;; \
			0) echo "Hasta luego."; break ;; \
			*) echo "Opción no válida." ;; \
		esac; \
	done

configure:
	$(CMAKE) -S . -B $(BUILD_DIR) -DBUILD_TESTING=ON

build: configure
	$(CMAKE) --build $(BUILD_DIR) --parallel $(JOBS)

test: build
	$(CTEST) --test-dir $(BUILD_DIR) --output-on-failure

run: build
	$(EXECUTABLE)

clean:
	@if [ -d "$(BUILD_DIR)" ]; then \
		$(CMAKE) --build $(BUILD_DIR) --target clean; \
	else \
		echo "No existe una compilación para limpiar."; \
	fi

rebuild: clean build

package:
	@echo "Packaging todavía no está configurado."
	@exit 1

install:
	@echo "Instalación todavía no está configurada."

help:
	@echo "Bacus Explorer"
	@echo "make       - Abrir el menú interactivo"
	@echo "make build - Compilar Linux"
	@echo "make test  - Ejecutar tests"
	@echo "make run   - Ejecutar Bacus Explorer"
	@echo "make clean - Limpiar compilación"
