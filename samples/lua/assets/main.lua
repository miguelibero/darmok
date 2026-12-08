function init()
    local program = StandardProgramLoader.load(StandardProgramType.Forward)
    local cubeMesh = MeshData.new_cube():create_mesh(program.vertex_layout)
    local greenMat = Material.new(Color.green)

    local scene = app:add_component(SceneAppComponent).scene

    local camEntity = scene:create_entity()
    local camTrans = camEntity:add_component(Transform, { 0, 2, -2 })
    camTrans:look_at({ 0, 0, 0 })
    local cam = camEntity:add_component(Camera)
    cam:set_perspective(Math.radians(60), 0.3, 1000)
    cam:add_component(ForwardRenderer)
    cam:add_component(LightingRenderComponent)

    local freelook = scene:add_component(FreelookController, cam)

    local lightEntity = scene:create_entity()
    local lightTrans = lightEntity:add_component(Transform)
    lightTrans.position = { -1, 1, -1 }
    lightTrans:look_at({ 0, 0, 0 })
    lightEntity:add_component(PointLight, 2)
        .range = 40
    lightEntity:add_component(AmbientLight, 0.4)

    local meshEntity = scene:create_entity()
    local meshTrans = meshEntity:add_component(Transform)
    meshEntity:add_component(Renderable, cubeMesh, greenMat)

    local speed = 0.1

    function move_mesh(tag)
        if freelook.enabled then
            return
        end
        local dir = Vec3.zero
        if tag == "left" then
            dir = Vec3.left
        elseif tag == "right" then
            dir = Vec3.right
        elseif tag == "forward" then
            dir = Vec3.forward
        elseif tag == "back" then
            dir = Vec3.backward
        end
        meshTrans.position = meshTrans.position + (dir * speed)
    end

    local groundPlane = Plane.new(Vec3.up);

    function move_mouse()
        if freelook.enabled then
            return
        end
        local p = app.input.mouse.position
        p = app.window:window_to_screen_point(p)
        local ray = cam:screen_point_to_ray(p)
        local dist = ray:intersect(groundPlane)
        if dist ~= nil then
            meshTrans.position = ray * dist;
        end
    end

    app.input:add_listener("left", {
        KeyboardKey.Left, KeyboardKey.A,
        { GamepadStick.Left, InputDirType.Left }
    }, move_mesh)
    app.input:add_listener("right", {
        KeyboardKey.Right, KeyboardKey.D,
        { GamepadStick.Left, InputDirType.Right }
    }, move_mesh)
    app.input:add_listener("forward", {
        KeyboardKey.Up, KeyboardKey.W,
        { GamepadStick.Left, InputDirType.Up }
    }, move_mesh)
    app.input:add_listener("back", {
        KeyboardKey.Down, KeyboardKey.S,
        { GamepadStick.Left, InputDirType.Down }
    }, move_mesh)
    app.input:add_listener("mouse", MouseButton.Left, move_mouse)

    -- load the texture in the background, the cube stays green until it is ready
    app:start_coroutine(function()
        local tex, err = coroutine.yield(app.assets:load_texture_async("test.png"))
        if tex == nil then
            print("could not load texture: " .. tostring(err))
            return
        end
        greenMat:set_texture(tex)
    end)

end