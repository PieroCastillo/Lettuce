# Estado Actual del Proyecto — Lettuce

**Fecha:** 2026-12-11  
**Repositorio:** `Lettuce` (C++23 / Vulkan 1.3 / Slang)

---

## 1. Resumen Ejecutivo

**Lettuce** es una librería de gráficos en tiempo real basada en **Vulkan 1.3** y escrita en **C++23**, orientada a diseño, ingeniería y alto rendimiento. Actualmente cuenta con una base sólida de **RHI (Rendering Hardware Interface)**, infraestructura de memoria GPU con RAII, un renderer **2D** (*Quimera*), passes de renderizado **3D** (*Rendering*), un sistema de **UI** propio en desarrollo y utilidades de carga de assets y fuentes.

El proyecto se encuentra en fase de desarrollo activo (`0.0.1.0`), con 11 aplicaciones de ejemplo (*samples*) que cubren desde triángulos básicos y *mesh shaders* hasta *deferred rendering*, *indirect drawing*, simulación FEM y *UI overlay*.

---

## 2. Stack Tecnológico y Build

- **Lenguaje:** C++23 (`set_languages("c++latest")` en `xmake.lua`).
- **Build System:** `xmake` (compila `Lettuce` como librería compartida `.dll`/`.so` y los *samples* como binarios).
- **API Gráfica:** Vulkan 1.3 mediante `volk` (carga dinámica, `VK_NO_PROTOTYPES`) y `VMA` (`vulkan-memory-allocator`).
- **Shaders:** **Slang** (`src/**.slang` compilados mediante regla personalizada en `rules/`).
- **Dependencias principales:**
  - Geometría y assets: `glm`, `fastgltf`, `ktx` (KTX2), `meshoptimizer`, `tetgen`, `libigl`.
  - Texto y UI: `freetype`, `harfbuzz`, `imgui` (en samples).
  - Ventana / Plataforma: `glfw` (Windows Win32 y Linux Wayland).
- **Calidad / Sanitizers:** Soporte en `xmake.lua` para modos `debug`/`release` y sanitizers (`asan`, `tsan`, `ubsan`).

---

## 3. Arquitectura por Módulos

### 3.1 `Core` — RHI sobre Vulkan 1.3
Ubicación: `include/Lettuce/Core/`, `src/Core/`
- **Gestión de dispositivo y presentación:** `Device`, `DeviceImpl`, `Swapchain` (con redimensionamiento automático).
- **Comandos y sincronización:** `CommandAllocator`, `CommandBuffer` (soporte para *transient command buffers* y sincronización automática), `MemoryCopyCmd`.
- **Recursos y memoria:** Sistema basado en *handles* (`ResourcePool`), `MemoryView`, `TextureView`, `Sampler`, `SparseOps`, `vmaImpl`.
- **Pipelines y shaders:** `Pipeline`, `ShaderBinary`, `DescriptorTable` (modelo de *Descriptor Heap* para *Storage Textures*, *Samplers* y *Sampled Images*).
- **Ejecución avanzada y profiling:** `IndirectCommandList` (soporte de *indirect drawing*), `QueryHeap` (soporte reciente para *queries* de GPU).

### 3.2 `Foundations` — Infraestructura GPU RAII
Ubicación: `include/Lettuce/Foundations/`, `src/Foundations/`
- Contenedores y punteros inteligentes sobre memoria GPU:
  - `GpuUniquePtr`, `GpuSpan`
  - `GpuMappedVector`, `GpuStorageVector`, `GpuUploadVector`
  - `GpuPoolAllocator`
- `Loader` para carga base de recursos.

### 3.3 `Quimera` — Renderer 2D
Ubicación: `include/Lettuce/Quimera/`, `src/Quimera/`
- Renderer 2D de un solo pass (*one-pass library*) basado en rasterizador por hardware.
- Geometría independiente de coordenadas.
- Componentes: `Surface`, `SurfaceImpl`, `SurfaceCommandBuffer`, `Surface_SetChange`, `colors`, `typesAccessData`, `typesStorage` y shaders Slang (`comp.surface.slang`, `funcs.part.slang`, `types.part.slang`).

### 3.4 `Rendering` — Passes y Renderizado 3D
Ubicación: `include/Lettuce/Rendering/`, `src/Rendering/`
- **Escena y abstracción de passes:** `SceneView`, `ShapesView`, `BasePass`, `AsyncRecorder`.
- **Passes implementados:**
  - `DeferredPlus/MaterialShadingPass` (+ `.slang`)
  - `Shapes/ShapeRenderPass` (+ `.slang`)
  - `Debug/DebugPass` (+ `.slang`)
- **Librería compartida de shaders (`shaderShared/`):**
  - `std.deferred`, `std.materials`, `std.mesh`, `std.shapes`, `std.shapes.gen`
  - `std.lighting`, `std.lighting.csm` (Cascaded Shadow Maps), `std.lighting.aux`, `std.lighting.types`
  - `std.packing`, `std.procedural`, `std.quat`, `std.scene`, `std.constants`.

### 3.5 `UI` — Sistema de Interfaz de Usuario
Ubicación: `include/Lettuce/UI/`, `src/UI/`
- Arquitectura orientada a **MVVM** (`mvvm.hpp`), `UIScene` / `UISceneImpl`, `input.hpp`, `styles.hpp`.
- **Controles actuales:** `Button`, `Label`, `Menu`, `StackView`, `primitives`.
- **Estilos:** `LightTheme.cpp`.

### 3.6 `Utils` — Utilidades
Ubicación: `include/Lettuce/Utils/`, `src/Utils/`
- `AssetLoader`: Carga de modelos **GLTF2** y texturas **KTX2**.
- `GlyphLoader`: Carga y rasterización de glifos (FreeType + HarfBuzz).
- `Camera3D`: Cámara 3D basada en cuaterniones.
- `FrameTimer`, `Algorithm`.

---

## 4. Samples Disponibles

El proyecto incluye 11 *samples* en `samples/`:
- **Básicos / RHI:** `helloTriangle`, `helloTriangleMesh` (mesh shaders), `uniform`, `textureLoad`, `indirectDrawing`, `asyncRecord`.
- **3D / Simulación:** `loadModel`, `deferredSpheres`, `fem` (Finite Element Method con `tetgen`/`libigl`).
- **2D / UI:** `movingSquares`, `simpleUIOverlay`.

---

## 5. Estado Actual, Cambios Recientes y Deuda Técnica

- **Actividad reciente en Git:**
  - `83acc3a`: Implementación de soporte de *queries* y optimización de passes de renderizado — incluye nota explícita **`TODO: fix black screen`**.
  - `b550c68`: Soporte de *queries* en `ExecuteIndirect` y `ShapeRenderPass`.
  - `c343dd4`: Habilitación de `shaderFloat16` en `setupFeaturesExtensions`.
- **Working tree:** `src/Core/CommandBuffer.cpp` tiene modificaciones locales sin commitear.
- **Brechas respecto al objetivo final (apps gráficas real-time, high performance, easy to develop):**
  1. **Estabilidad inmediata:** Resolver el *black screen* pendiente en el último commit y estabilizar `CommandBuffer.cpp`.
  2. **Integración de múltiples passes:** Existe `BasePass`, pero falta un grafo de renderizado (*Render Graph / Frame Graph*) o mecanismo declarativo que permita componer múltiples passes (3D, 2D Quimera, UI, Debug, Post-process) de forma sencilla y sin errores de sincronización manual.
  3. **Ergonomía de desarrollo (*Easy to develop*):** Falta documentación de API, guías de inicio rápido y un ciclo de iteración ágil (por ejemplo, *hot-reload* de shaders Slang).
  4. **Madurez de UI y 2D:** El módulo `UI` tiene controles iniciales (`Button`, `Label`, `Menu`, `StackView`), pero requiere layout completo, manejo de foco/eventos, más widgets y theming extensible para aplicaciones reales.
