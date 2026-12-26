darmok
====

![Dathon trying to explain the importance of Darmok](logo.png)

C++23 game engine combining opensource libraries & tools that I like

currently using:

* [bgfx](https://github.com/bkaradzic/bgfx) as the renderer
* [slang](https://github.com/shader-slang/slang) as the shader language
* [CMake](https://cmake.org/) as the build system 
* [vcpkg](https://vcpkg.io) as the package manager
* [glm](https://github.com/g-truc/glm) for 3d math
* [EnTT](https://github.com/skypjack/entt) as the entity component system
* [assimp](https://github.com/assimp/assimp) for generic asset loading (not in runtime)
* [LuaBridge3](https://github.com/kunitoki/LuaBridge3) C++ bindings for lua
* [luau](https://luau.org/) lua with a gradual type system
* [nlohmann-json](https://github.com/nlohmann/json) for parsing json
* [pugixml](https://pugixml.org/) for parsing xml
* [imgui](https://github.com/ocornut/imgui) for editor UI
* [RmlUI](https://github.com/mikke89/RmlUi) for ingame UI
* [ozz](https://github.com/guillaumeblanc/ozz-animation/) for 3d skeletal animations
* [protocol buffers](https://protobuf.dev/getting-started/cpptutorial/) for serialization
* [Jolt](https://github.com/jrouwe/JoltPhysics) for 3D physics
* [miniaudio](https://miniaud.io/) for audio
* [taskflow](https://github.com/taskflow/taskflow) for multithreading
* [tiny-process-lib](https://gitlab.com/eidheim/tiny-process-library) to run os processes
* [meshoptimizer](https://github.com/zeux/meshoptimizer) - to calculate tangents and optimize meshes
* [middleclass](https://github.com/kikito/middleclass) - small object orientation lua lib
* [cli11](https://github.com/CLIUtils/CLI11) - command line parser
* [tinyfiledialogs](https://sourceforge.net/projects/tinyfiledialogs/) - native file dialogs
* [magic_enum](https://github.com/Neargye/magic_enum) automatically convert enum types
* [utfcpp](https://github.com/nemtrif/utfcpp) for unicode string encoding
* [asio](https://think-async.com/Asio/) for network communications
* [fakeit](https://github.com/eranpeer/FakeIt) for mocks in unit tests

planned to use:
* [recast navigation](http://recastnav.com/) for pathfinding
* [BehaviorTree.CPP](https://www.behaviortree.dev/) for behavior trees
* [Box2D](https://box2d.org/) 2D physics
* [ldtk](https://ldtk.io/) for 2D level editor
* [spine](https://github.com/EsotericSoftware/spine-runtimes) for 2d skeletal animations
 backends

Trying to target the following platforms:
* desktop (windows, macos, linux)
* mobile (iOS, Android) (pending)

Some philosophical decisions (could be controversial)
* use modern C++ patterns where possible
* use as much stl as possible (need to look into memory management at some point)
* no naked pointers
* return `expected` for error handling (everything noexcept if possible)
* try to keep the API similar to Unity3D (where it makes sense) so that it's easy to port game logic

![editor screenshot](editor_screenshot.png)

### Working features

* bgfx window setup (GLFW on windows & linux)
* update logic methods with delta time
* C++ coroutines similar to Unity3d
    * support for cancelling tasks using std::stop_token
    * support for whenAny and whenAll
* renderer
    * point, spot, directional & ambient lights
    * forward render
        * unlit, gui
        * basic phong
        * PBR metallic-roughness
    * deferred render
        * PBR metallic-roughness
    * cascaded shadow mapping
        * ambient, directional, spot & point light shadows
    * camera culling (CPU & GPU)
    * slang shader support
* asset system
    * sprites and spritesheets
    * loading models using assimp (FBX, gltf, etc...)
    * serializing assets into protocol buffers
    * asyncronous loading with coroutines
* entity component scene using entt
    * transform, camera
    * type filtering
    * serialization using protocol buffers
    * lights
    * free look
* lua scripting
    * supports plain lua, luajit & luau
    * debugging support
    * coroutines with API similar to unity
    * script entity component (similar to Unity MonoBehavior)
* multiple UI options
    * imgui for tooling
    * RmlUI for ingame (support for multiple canvases)
* skeletal animations using ozz (reading from binary)
* 3d physics using jolt
    * rigidbodies
    * character controller
* command-line tools to export assets
    * shaders & vertex layouts
    * copy files
    * assimp scenes
    * ozz skeleton & animations
* text
    * dynamic font texture generation
    * signed distance field with border color
* play sounds and music (wav & mp3)
* editor using imgui

#### Upcoming

* editor improvements
    * check why the textures are not imported
    * asset filter input
    * entity filter input
    * select the asset when double clicking on the reference

#### In the future
* more unit tests
* performance
    * profiling
    * unify use of allocators everywhere
    * multithreaded updates ([Ubisoft](https://www.youtube.com/watch?v=X1T3IQ4N-3g))
* more renderer features
    * bloom
    * SSAO
    * clustered renderer
    * mesh instancing
    * baked shadowmaps
* physics 
    * 2d physics with box2d
    * 3d physics materials
* spine animations
* particle systems (probably effekseer)
* more sound options (spatialization, effects)
* animations
    * animation root motion & inverse kinematics
    * timeline animations on component properties
* maybe separate the imgui dependence in the editor to create a Qt editor?
* [openusd](https://github.com/PixarAnimationStudios/OpenUSD) scene format support
* far future: open wold maps
    * streamed scene loading
    * heightmaps and other tools for mapping

## Interesting Related Projects
* [SuperNovaEngine](https://github.com/skaarj1989/SupernovaEngine) a very similar engine
* [Cluster](https://github.com/pezcode/Cluster) - PBR shaders for bgfx
* [dome engine](https://github.com/domeengine/dome) - minimalist engine with wren as the scripting language
* [RaZ engine](https://github.com/Razakhel/RaZ) - C++17 game engine
* [forward+](https://www.3dgep.com/forward-plus/) - description of tiled forward renderer in DirectX 11

## Example code

```lua
function init()
    local program = StandardProgramLoader.load(StandardProgramType.Forward)
    local scene = app:add_component(SceneAppComponent).scene

    local camEntity = scene:create_entity()
    local camTrans = camEntity:add_component(Transform, { 0, 1, -1 })
    camTrans:look_at({ 0, 0, 0 })
    local cam = camEntity:add_component(Camera)
    cam:set_perspective(Math.radians(60), 0.3, 1000)
    cam:add_component(ForwardRenderer)
    cam:add_component(LightingRenderComponent)

    local lightEntity = scene:create_entity()
    lightEntity:add_component(AmbientLight, 0.2)
    lightEntity:add_component(Transform, { 1, 1, -1 })
    local light = lightEntity:add_component(PointLight, 2)
    light.range = 5

    local mesh = MeshData.new_sphere():create_mesh(program.vertex_layout)
    scene:create_entity():add_component(Renderable, mesh, program, Color.green)
end
```