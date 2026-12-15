# Roadmap de Desarrollo — Lettuce

**Objetivo:** Convertir **Lettuce** en una librería para aplicaciones gráficas en tiempo real de **alto rendimiento** (*high performance*) y **fácil desarrollo** (*easy to develop*), con UI integrada, múltiples passes componibles e integrables, y gráficos 2D/3D de primer nivel.

---

## Fase 0: Estabilización y Línea Base (Corto Plazo)
*Objetivo: Dejar la base RHI y los samples 100% funcionales y verificables.*

- [ ] **Fix crítico:** Resolver el `TODO: fix black screen` del commit `83acc3a` y revisar/commitear los cambios pendientes en `src/Core/CommandBuffer.cpp`.
- [ ] **Validación de samples:** Verificar que los 11 *samples* compilen y ejecuten correctamente en Debug (con Vulkan Validation Layers activas) y Release.
- [ ] **Sanitizers & CI local:** Ejecutar pruebas con `asan` / `ubsan` (`xmake f --san=asan`) para detectar fugas de memoria o *undefined behavior* en `Core`, `Foundations` y `Quimera`.
- [ ] **Profiling base:** Aprovechar el soporte recién añadido de `QueryHeap` para medir tiempos de GPU en `deferredSpheres` y `ShapeRenderPass`.

---

## Fase 1: Passes Integrables y Ergonomía del RHI (Prioridad Alta)
*Objetivo: Hacer que combinar muchos passes (3D, 2D, UI, post-proceso) sea trivial, seguro y rápido.*

- [ ] **Render Graph / Frame Graph ligero:**
  - Evolucionar `BasePass` hacia un sistema declarativo de passes donde cada pass declare sus entradas/salidas (texturas, buffers, *attachment* de color/profundidad).
  - Resolución automática de barreras de memoria, transiciones de *layout* y *transient resources* (aliasing en VMA).
  - Facilitar la composición: `ScenePass -> PostProcessPass -> Quimera2DPass -> UIPass -> DebugPass`.
- [ ] **Hot-Reload de Shaders (Slang):**
  - Detección de cambios en archivos `.slang` en tiempo de ejecución y recompilación/recreación automática de `Pipeline` sin reiniciar la aplicación.
- [ ] **Mejoras en RHI (`Core`):**
  - Mensajes de error y validación más claros en `Device`, `Pipeline` y `Swapchain`.
  - Soporte robusto de *async compute* y colas de transferencia dedicadas (potenciando `AsyncRecorder`).

---

## Fase 2: Gráficos 2D (Quimera) y Sistema de UI Completo
*Objetivo: Permitir construir interfaces ricas y herramientas/apps interactivas sin depender de ImGui.*

- [ ] **Motor de Layout y Eventos (`UI`):**
  - Sistema de layout flexible (Flexbox/Grid o *constraints* sobre `StackView`).
  - Enrutamiento completo de eventos de entrada (`input.hpp`): *hover*, *focus*, *drag & drop*, teclado, rueda de ratón y *clipping* jerárquico.
- [ ] **Catálogo de Controles:**
  - Ampliar más allá de `Button`, `Label`, `Menu` y `StackView`: `TextInput`, `Slider`, `Checkbox`, `ScrollView`, `TabView`, `Panel`/`Dock`, `TreeView`.
- [ ] **Tipografía y Renderizado 2D (`Quimera` + `GlyphLoader`):**
  - Atlas de glifos dinámico con **FreeType + HarfBuzz** (soporte de texto multilínea, *kerning*, *rich text* y renderizado nítido tipo SDF/MSDF).
  - Primitivas 2D avanzadas en `Quimera`: gradientes, bordes redondeados, sombras, *clipping rects* y curvas/paths vectoriales.
- [ ] **Theming y MVVM:**
  - Consolidar `styles.hpp` para soportar múltiples temas (*DarkTheme* además de `LightTheme`) y *data binding* limpio en `mvvm.hpp`.

---

## Fase 3: Renderizado 3D Real-Time y Alto Rendimiento
*Objetivo: Escalar escenas complejas manteniendo frame times bajos y estables.*

- [ ] **Consolidar `DeferredPlus / MaterialShadingPass`:**
  - Iluminación PBR completa, múltiples luces (Tiled/Clustered Deferred+), y sombras con `std.lighting.csm.part.slang`.
- [ ] **GPU-Driven Rendering:**
  - Aprovechar `IndirectCommandList`, `meshoptimizer` y *Mesh Shaders* (`helloTriangleMesh`) para *frustum/occlusion culling* en GPU y *LOD* automático.
- [ ] **Post-Procesado Modular:**
  - Passes integrables estándar: *Tone Mapping*, *Bloom*, *FXAA/TAA*, *SSAO/GTAO*.
- [ ] **Multi-threading:**
  - Grabación paralela de *command buffers* en CPU y envío ordenado al `Device`.

---

## Fase 4: Developer Experience (DX), Tooling y Ecosistema
*Objetivo: Que cualquier desarrollador pueda empezar una app gráfica en minutos.*

- [ ] **App Framework / Boilerplate mínimo:**
  - Proveer una capa opcional de aplicación (ventana + input + loop + swapchain + UI + RenderGraph) para reducir el código repetitivo de `samples/include/AppCommon.hpp`.
- [ ] **Debug & Profiling Overlay integrado:**
  - Usar `DebugPass` + `UI` + `QueryHeap` para mostrar métricas en tiempo real (FPS, *frame time* por pass, uso de VRAM en VMA, conteo de *draw calls*).
- [ ] **Documentación y Guías:**
  - Guías en `docs/` para: arquitectura de `Core`, cómo escribir un `Pass` integrable, guía de `Quimera` 2D y guía de `UI`.
- [ ] **Soporte Multiplataforma y CI:**
  - Pipeline automatizado de compilación para Windows (MSVC/Clang) y Linux (Wayland).
