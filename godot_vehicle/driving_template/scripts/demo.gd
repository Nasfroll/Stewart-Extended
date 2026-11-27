extends Node3D
## Small playable scene, not a cutscene editor. The ground is temporary test geometry.
const Actor = preload("res://scripts/fg_actor.gd")
const Vehicle = preload("res://scripts/fg_vehicle.gd")
var vehicle_profiles: Array = []
var cars: Array[FGVehicle] = []
var driving: FGVehicle
var selected_vehicle: int = 0
var speed_label: Label
var vehicle_select: OptionButton
var walking_camera_length: float = 4.5
var exit_requested: bool = false
var test_car: FGVehicle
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
	_make_vehicles()
	Input.mouse_mode = Input.MOUSE_MODE_CAPTURED
	_show("Подойди к машине и нажми E. Или выбери транспорт в меню Esc.", 5.0)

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
	_block(Vector3(0, -0.2, 0), Vector3(160, 0.4, 160), Color("a0b58a"))
	_block(Vector3(0, -0.01, 0), Vector3(8.0, 0.05, 150), Color("bcc4ce"))
	for p in [Vector3(-11, 0.75, -9), Vector3(11, 0.75, -9), Vector3(-11, 0.75, 9), Vector3(11, 0.75, 9)]:
		_block(p, Vector3(3, 1.5, 3), Color("dfcfb9"))
	# Wide test road and low ramps for suspension.
	_block(Vector3(0, -0.02, 34), Vector3(38, 0.06, 75), Color("626a73"))
	_block(Vector3(-8, 0.08, 24), Vector3(4, 0.16, 1.0), Color("d2ad54"))
	_block(Vector3(8, 0.08, 24), Vector3(4, 0.16, 1.0), Color("d2ad54"))
	for x in [-22.0, 22.0]:
		_block(Vector3(x, 0.45, 37), Vector3(0.7, 0.9, 70), Color("b7b7b7"))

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
	arm.collision_mask = 1 | 4 | 8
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
	title.text = "FAMILY GUY • NPC + Vehicles v0.7.3"
	title.add_theme_font_size_override("font_size", 22)
	vbox.add_child(title)
	hint = Label.new()
	hint.text = "WASD — движение  |  Shift — бег  |  Space — прыжок\nМышь — камера  |  E — взаимодействие  |  T — тест речи\nR — сброс  |  F3 — коллизии  |  Esc — мышь\nE — войти/выйти  |  WASD — руль/газ  |  Space — тормоз  |  O — двери"
	vbox.add_child(hint)
	message = Label.new()
	message.add_theme_color_override("font_color", Color("ffe8a6"))
	vbox.add_child(message)
	speed_label = Label.new()
	vbox.add_child(speed_label)
	vehicle_select = OptionButton.new()
	vehicle_select.custom_minimum_size.x = 280
	vbox.add_child(vehicle_select)
	var spawn_button := Button.new()
	spawn_button.text = "Заменить тестовую машину (пешком)"
	spawn_button.pressed.connect(_replace_test_car)
	vbox.add_child(spawn_button)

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
				if mouse_locked and driving == null:
					player.wants_jump = true
			KEY_R:
				if driving != null:
					driving.reset_vehicle()
				else:
					player.position = Vector3(0, 0.1, 0)
					player.velocity = Vector3.ZERO
			KEY_E:
				if driving != null:
					exit_requested = true
					return
				var car := _nearest_car()
				if car != null:
					_enter_car(car)
					return
				var other := _nearest()
				if other != null:
					other.converse_with(player)
					player.converse_with(other)
					_show("Привет, " + str(other.name).split("_Rig_Geo")[0] + "! (тест взаимодействия)", 4.0)
				else:
					_show("Подойди ближе к персонажу.")
			KEY_O:
				var car := driving if driving != null else _nearest_car()
				if car != null and not car.doors.is_empty():
					car.toggle_doors()
				else:
					_show("Отдельные двери доступны только у школьного автобуса.")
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
				if driving != null:
					return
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
	if exit_requested:
		exit_requested = false
		if driving != null:
			_exit_car()
	if driving != null:
		driving.throttle = -input.y
		driving.turn = -input.x
		driving.handbrake = mouse_locked and Input.is_physical_key_pressed(KEY_SPACE)
		speed_label.text = "%s  |  %.0f км/ч" % [str(driving.profile["name"]), driving.speed_kmh()]
		yaw.global_position = yaw.global_position.lerp(driving.global_position + Vector3(0, maxf(1.6, driving.body_size.y * 0.8), 0), minf(delta * 12.0, 1.0))
		if driving.position.y < -10.0:
			driving.reset_vehicle()
		_tick_message(delta)
		return
	speed_label.text = "Пешком"
	var local: Vector3 = Vector3(input.x, 0, input.y)
	player.move_input = (yaw.basis * local).limit_length(1.0)
	player.wants_run = Input.is_physical_key_pressed(KEY_SHIFT)
	if player.position.y < -10:
		player.position = Vector3(0, 0.1, 0)
		player.velocity = Vector3.ZERO
	# Avoid a physics interpolation delay on the camera target.
	yaw.global_position = yaw.global_position.lerp(player.global_position + Vector3(0, 1.45, 0), minf(delta * 16.0, 1.0))
	_tick_message(delta)

func _tick_message(delta: float) -> void:
	if message_timer > 0:
		message_timer -= delta
		if message_timer <= 0 and message != null:
			message.text = ""


func _make_vehicles() -> void:
	var parsed: Variant = JSON.parse_string(FileAccess.get_file_as_string("res://vehicle_physics.json"))
	if not parsed is Array:
		push_error("Missing vehicle_physics.json")
		return
	vehicle_profiles = parsed
	for i in range(vehicle_profiles.size()):
		var p: Dictionary = vehicle_profiles[i]
		vehicle_select.add_item(str(p["name"]) + ("" if p["drivable"] else " (прицеп)"))
		if p["name"] == "CarGriffin":
			selected_vehicle = i
	vehicle_select.select(selected_vehicle)
	test_car = _spawn_car(selected_vehicle, Vector3(-5, 0.85, 2))
	for i in range(vehicle_profiles.size()):
		var p: Dictionary = vehicle_profiles[i]
		if p["name"] == "CarPolice":
			_spawn_car(i, Vector3(12, 0.85, 2))
		elif p["name"] == "ShortbusDoorsOpen":
			_spawn_car(i, Vector3(-13, 0.85, 19))

func _spawn_car(index: int, at: Vector3) -> FGVehicle:
	if index < 0 or index >= vehicle_profiles.size():
		return null
	var car: FGVehicle = Vehicle.new()
	car.configure(vehicle_profiles[index])
	car.position = at
	add_child(car)
	if not car.ready_ok:
		car.queue_free()
		return null
	cars.append(car)
	return car

func _replace_test_car() -> void:
	if driving != null:
		_show("Сначала выйди из машины.")
		return
	if vehicle_profiles.is_empty():
		return
	var at := Vector3(-5, 0.85, 30)
	if player.global_position.distance_to(at) < 15.0:
		_show("Отойди от зоны появления машины на 15 м.")
		return
	if is_instance_valid(test_car):
		cars.erase(test_car)
		remove_child(test_car)
		test_car.queue_free()
	test_car = _spawn_car(vehicle_select.selected, at)
	_show("Тестовая машина на площадке впереди по дороге (+Z, 30 м).")

func _nearest_car() -> FGVehicle:
	var best: FGVehicle = null
	var distance := 1.65
	for car in cars:
		if not is_instance_valid(car) or not car.ready_ok or car.freeze or car.occupied:
			continue
		var d := car.interaction_distance(player.global_position)
		if d < distance and absf(player.global_position.y - car.global_position.y) < 2.5:
			best = car
			distance = d
	return best

func _enter_car(car: FGVehicle) -> void:
	if car.speed_kmh() > 5.0:
		_show("Останови автомобиль перед посадкой.")
		return
	driving = car
	car.occupied = true
	car.sleeping = false
	player.move_input = Vector3.ZERO
	player.velocity = Vector3.ZERO
	player._talk_time = 0.0
	player._talk_target = null
	player.wants_jump = false
	player.wants_run = false
	player.set_physics_process(false)
	player.collision_layer = 0
	player.collision_mask = 0
	player.remove_from_group("fg_actors")
	player.hide()
	walking_camera_length = arm.spring_length
	arm.add_excluded_object(car.get_rid())
	arm.spring_length = maxf(6.5, car.body_size.z * 1.15)
	yaw.rotation.y = car.rotation.y + PI
	_show("WASD — управление, Space — тормоз, E — выход.")

func _exit_car() -> void:
	if driving.speed_kmh() > 3.0:
		_show("Сначала останови автомобиль.")
		return
	var space := get_world_3d().direct_space_state
	var chosen := Vector3.ZERO
	var found := false
	for candidate in driving.exit_positions(player.collision_radius):
		var ray := PhysicsRayQueryParameters3D.create(candidate + Vector3.UP * 4.0, candidate - Vector3.UP * 5.0, 1)
		var hit := space.intersect_ray(ray)
		if hit.is_empty():
			continue
		var normal: Vector3 = hit["normal"]
		if normal.y < 0.7:
			continue
		var feet: Vector3 = hit["position"] + Vector3.UP * 0.06
		var query := PhysicsShapeQueryParameters3D.new()
		query.shape = player._body_collider.shape
		query.transform = Transform3D(Basis.IDENTITY, feet + Vector3.UP * (player._body_height * 0.5))
		query.collision_mask = 1 | 2 | 4 | 8
		if space.intersect_shape(query, 1).is_empty():
			chosen = feet
			found = true
			break
	if not found:
		_show("Выход заблокирован. Переставь машину.")
		return
	driving.occupied = false
	driving.throttle = 0.0
	driving.turn = 0.0
	driving.handbrake = false
	arm.remove_excluded_object(driving.get_rid())
	driving = null
	player.global_position = chosen
	player.velocity = Vector3.ZERO
	player.collision_layer = 2
	player.collision_mask = 1 | 2 | 4 | 8
	player.add_to_group("fg_actors")
	player.show()
	player.set_physics_process(true)
	arm.spring_length = walking_camera_length
	_show("Ты вышел из машины.")
