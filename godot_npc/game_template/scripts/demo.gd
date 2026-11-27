extends Node3D
## Small playable scene, not a cutscene editor. The ground is temporary test geometry.
const Actor = preload("res://scripts/fg_actor.gd")
var catalog: Dictionary = {}
var player: FGActor
var npcs: Array[FGActor] = []
var yaw: Node3D
var pitch: Node3D
var arm: SpringArm3D
var camera: Camera3D
var message: Label
var hint: Label
var mouse_locked: bool = true
var message_timer: float = 0.0

func _ready() -> void:
	var file := FileAccess.open("res://character_library.json", FileAccess.READ)
	if file == null:
		push_error("Cannot open character_library.json")
		return
	var parsed: Variant = JSON.parse_string(file.get_as_text())
	if not parsed is Dictionary:
		push_error("Invalid character library")
		return
	catalog = parsed.get("characters", {})
	_make_world()
	_make_ui()
	player = _spawn("Lois_Rig_Geo", Vector3(0, 0.05, 0), true)
	if player == null:
		return
	_make_camera()
	var mort := _spawn("MortGoldmanNPC_Rig_Geo_no_props", Vector3(-3.2, 0.05, -4.5))
	if mort != null:
		mort.set_route(PackedVector3Array([Vector3(-3.2, 0, -4.5), Vector3(-7, 0, -4.5), Vector3(-7, 0, 0.0), Vector3(-3.2, 0, 0.0)]))
	var quagmire := _spawn("Quagmire_Rig_Geo", Vector3(4.0, 0.05, -4.0))
	if quagmire != null:
		quagmire.set_route(PackedVector3Array([Vector3(4, 0, -4), Vector3(8, 0, -4), Vector3(8, 0, 1), Vector3(4, 0, 1)]))
	var cleveland := _spawn("Cleveland_Rig_Geo", Vector3(5, 0.05, 5))
	if cleveland != null:
		cleveland.set_route(PackedVector3Array([Vector3(5, 0, 5), Vector3(8, 0, 5), Vector3(8, 0, 8), Vector3(5, 0, 8)]))
	_spawn("Joe_NPC_Rig_Geo_no_props", Vector3(-4.0, 0.05, 5.0))
	_spawn("Peter_Rig_Geo", Vector3(0, 0.05, -7.0))
	_spawn("Consuela_Rig_Geo_no_props", Vector3(-8.5, 0.05, 5.0))
	Input.mouse_mode = Input.MOUSE_MODE_CAPTURED
	_show("Тестовая площадка готова. Подойди к NPC и нажми E.", 4.0)

func _spawn(id: String, at: Vector3, is_player: bool = false) -> FGActor:
	if not catalog.has(id):
		push_warning("No character " + id)
		return null
	var actor: FGActor = Actor.new()
	actor.name = id
	actor.configure(catalog[id], is_player)
	actor.position = at
	add_child(actor)
	if not actor.ready_ok:
		actor.queue_free()
		return null
	if not is_player:
		npcs.append(actor)
		var label := Label3D.new()
		label.text = id.split("_Rig_Geo")[0]
		label.billboard = BaseMaterial3D.BILLBOARD_ENABLED
		label.font_size = 30
		label.outline_size = 6
		label.pixel_size = 0.006
		label.position.y = float(actor.profile.get("height", 1.75)) + 0.30
		actor.add_child(label)
	return actor

func _make_world() -> void:
	var env := WorldEnvironment.new()
	var settings := Environment.new()
	settings.background_mode = Environment.BG_COLOR
	settings.background_color = Color("9ec8e3")
	settings.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	settings.ambient_light_color = Color("e8efff")
	settings.ambient_light_energy = 0.65
	env.environment = settings
	add_child(env)
	var sun := DirectionalLight3D.new()
	sun.rotation_degrees = Vector3(-50, -30, 0)
	sun.light_energy = 1.15
	sun.shadow_enabled = true
	add_child(sun)
	_block(Vector3(0, -0.2, 0), Vector3(30, 0.4, 30), Color("a0b58a"))
	_block(Vector3(0, -0.01, 0), Vector3(3.0, 0.05, 27), Color("bcc4ce"))
	for p in [Vector3(-11, 0.75, -9), Vector3(11, 0.75, -9), Vector3(-11, 0.75, 9), Vector3(11, 0.75, 9)]:
		_block(p, Vector3(3, 1.5, 3), Color("dfcfb9"))

func _block(at: Vector3, size: Vector3, color: Color) -> void:
	var body := StaticBody3D.new()
	body.position = at
	body.collision_layer = 1
	body.collision_mask = 0
	add_child(body)
	var mesh := MeshInstance3D.new()
	var box := BoxMesh.new()
	box.size = size
	mesh.mesh = box
	var mat := StandardMaterial3D.new()
	mat.albedo_color = color
	mesh.material_override = mat
	body.add_child(mesh)
	var col := CollisionShape3D.new()
	var shape := BoxShape3D.new()
	shape.size = size
	col.shape = shape
	body.add_child(col)

func _make_camera() -> void:
	yaw = Node3D.new()
	add_child(yaw)
	yaw.position = player.position + Vector3(0, 1.45, 0)
	pitch = Node3D.new()
	pitch.rotation.x = deg_to_rad(-12)
	yaw.add_child(pitch)
	arm = SpringArm3D.new()
	arm.spring_length = 4.5
	arm.collision_mask = 1 | 4
	arm.add_excluded_object(player.get_rid())
	arm.margin = 0.1
	pitch.add_child(arm)
	camera = Camera3D.new()
	camera.current = true
	camera.fov = 70
	arm.add_child(camera)

func _make_ui() -> void:
	var canvas := CanvasLayer.new()
	add_child(canvas)
	var panel := PanelContainer.new()
	panel.position = Vector2(18, 16)
	canvas.add_child(panel)
	var vbox := VBoxContainer.new()
	panel.add_child(vbox)
	var title := Label.new()
	title.text = "FAMILY GUY • NPC test v0.7.0"
	title.add_theme_font_size_override("font_size", 22)
	vbox.add_child(title)
	hint = Label.new()
	hint.text = "WASD — движение  |  Shift — бег  |  Space — прыжок\nМышь — камера  |  E — взаимодействие  |  T — тест речи\nR — вернуть Лоис  |  F3 — коллизии  |  Esc — мышь"
	vbox.add_child(hint)
	message = Label.new()
	message.add_theme_color_override("font_color", Color("ffe8a6"))
	vbox.add_child(message)

func _show(text: String, seconds: float = 3.0) -> void:
	if message != null:
		message.text = text
	message_timer = seconds

func _nearest() -> FGActor:
	var best: FGActor = null
	var distance: float = 3.5
	for actor in npcs:
		if not is_instance_valid(actor):
			continue
		var d: float = actor.global_position.distance_to(player.global_position)
		if d < distance:
			best = actor
			distance = d
	return best

func _unhandled_input(event: InputEvent) -> void:
	if player == null or yaw == null:
		return
	if event is InputEventMouseMotion and mouse_locked:
		yaw.rotate_y(-event.relative.x * 0.003)
		pitch.rotation.x = clampf(pitch.rotation.x - event.relative.y * 0.003, deg_to_rad(-65), deg_to_rad(35))
	elif event is InputEventMouseButton and event.pressed:
		if event.button_index == MOUSE_BUTTON_LEFT and not mouse_locked:
			mouse_locked = true
			Input.mouse_mode = Input.MOUSE_MODE_CAPTURED
		elif event.button_index == MOUSE_BUTTON_WHEEL_UP:
			arm.spring_length = maxf(2.0, arm.spring_length - 0.45)
		elif event.button_index == MOUSE_BUTTON_WHEEL_DOWN:
			arm.spring_length = minf(8.0, arm.spring_length + 0.45)
	elif event is InputEventKey and event.pressed and not event.echo:
		var key: int = event.physical_keycode if event.physical_keycode != 0 else event.keycode
		match key:
			KEY_ESCAPE:
				mouse_locked = not mouse_locked
				Input.mouse_mode = Input.MOUSE_MODE_CAPTURED if mouse_locked else Input.MOUSE_MODE_VISIBLE
			KEY_SPACE:
				if mouse_locked:
					player.wants_jump = true
			KEY_R:
				player.position = Vector3(0, 0.1, 0)
				player.velocity = Vector3.ZERO
			KEY_E:
				var other := _nearest()
				if other != null:
					other.converse_with(player)
					player.converse_with(other)
					_show("Привет, " + str(other.name).split("_Rig_Geo")[0] + "! (тест взаимодействия)", 4.0)
				else:
					_show("Подойди ближе к персонажу.")
			KEY_F3:
				for item in get_tree().get_nodes_in_group("fg_actors"):
					var actor := item as FGActor
					if actor == null or not actor.ready_ok:
						continue
					if actor.has_node("CollisionPreview"):
						actor.get_node("CollisionPreview").queue_free()
					else:
						var preview := MeshInstance3D.new()
						preview.name = "CollisionPreview"
						var mesh := CylinderMesh.new()
						mesh.top_radius = actor.collision_radius
						mesh.bottom_radius = actor.collision_radius
						mesh.height = actor._body_height
						preview.mesh = mesh
						preview.position.y = mesh.height * 0.5
						var mat := StandardMaterial3D.new()
						mat.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
						mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
						mat.albedo_color = Color(0.1, 0.8, 1.0, 0.23)
						preview.material_override = mat
						preview.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
						actor.add_child(preview)
			KEY_T:
				var voice: AudioStream = load("res://dialogues/test_voice_ru.wav") as AudioStream
				if player.play_voice(voice, "res://dialogues/test_voice_ru.json"):
					_show("Тестовая звуковая дорожка Лоис", 6.5)
				else:
					_show("Не удалось запустить Lip Sync. Проверь журнал Godot.")

func _physics_process(delta: float) -> void:
	if player == null or yaw == null:
		return
	var input: Vector2 = Vector2.ZERO
	if mouse_locked:
		input.x = (1.0 if Input.is_physical_key_pressed(KEY_D) else 0.0) - (1.0 if Input.is_physical_key_pressed(KEY_A) else 0.0)
		input.y = (1.0 if Input.is_physical_key_pressed(KEY_S) else 0.0) - (1.0 if Input.is_physical_key_pressed(KEY_W) else 0.0)
	var local: Vector3 = Vector3(input.x, 0, input.y)
	player.move_input = (yaw.basis * local).limit_length(1.0)
	player.wants_run = Input.is_physical_key_pressed(KEY_SHIFT)
	if player.position.y < -10:
		player.position = Vector3(0, 0.1, 0)
		player.velocity = Vector3.ZERO
	# Avoid a physics interpolation delay on the camera target.
	yaw.global_position = yaw.global_position.lerp(player.global_position + Vector3(0, 1.45, 0), minf(delta * 16.0, 1.0))
	if message_timer > 0:
		message_timer -= delta
		if message_timer <= 0 and message != null:
			message.text = ""
