extends Node3D

const Parts = preload("res://vehicle_parts.gd")
var rig
var current: Node3D
var camera: Camera3D
var picker: OptionButton
var info: Label
var speed_slider: HSlider
var steer_slider: HSlider
var door_slider: HSlider
var orbit: CheckButton
var entries: Array = []
var angle := 0.85
var radius := 10.0
var target := Vector3.ZERO

func _ready() -> void:
	var environment := WorldEnvironment.new()
	var env := Environment.new()
	env.background_mode = Environment.BG_COLOR
	env.background_color = Color("263344")
	env.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	env.ambient_light_color = Color.WHITE
	env.ambient_light_energy = 0.75
	environment.environment = env
	add_child(environment)
	var light := DirectionalLight3D.new()
	light.rotation_degrees = Vector3(-45, -35, 0)
	light.light_energy = 1.0
	add_child(light)
	camera = Camera3D.new()
	camera.far = 400.0
	add_child(camera)
	camera.current = true
	rig = Parts.new()
	add_child(rig)
	var floor := MeshInstance3D.new()
	var plane := PlaneMesh.new()
	plane.size = Vector2(70, 70)
	floor.mesh = plane
	var material := StandardMaterial3D.new()
	material.albedo_color = Color("53616d")
	floor.material_override = material
	floor.position.y = -0.035
	add_child(floor)
	var layer := CanvasLayer.new()
	add_child(layer)
	var panel := PanelContainer.new()
	panel.position = Vector2(16, 16)
	panel.custom_minimum_size = Vector2(360, 0)
	layer.add_child(panel)
	var box := VBoxContainer.new()
	panel.add_child(box)
	var heading := Label.new()
	heading.text = "Stewart Extended v0.7.2 — Vehicles"
	box.add_child(heading)
	picker = OptionButton.new()
	picker.clip_text = true
	box.add_child(picker)
	picker.item_selected.connect(_load_vehicle)
	info = Label.new()
	box.add_child(info)
	speed_slider = _slider(box, "Wheel spin (visual)", -12.0, 12.0, 2.0)
	steer_slider = _slider(box, "Front steering (degrees)", -35.0, 35.0, 0.0)
	door_slider = _slider(box, "Door offset from source pose", -90.0, 90.0, 0.0)
	orbit = CheckButton.new()
	orbit.text = "Auto orbit camera"
	orbit.button_pressed = true
	box.add_child(orbit)
	var reset := Button.new()
	reset.text = "Reset pose / camera"
	reset.pressed.connect(_reset)
	box.add_child(reset)
	var file := FileAccess.open("res://vehicle_manifest.json", FileAccess.READ)
	if file == null:
		info.text = "Manifest not found"
		return
	var data = JSON.parse_string(file.get_as_text())
	if not data is Array:
		info.text = "Invalid manifest"
		return
	entries = data
	var first := 0
	for i in entries.size():
		picker.add_item(entries[i]["name"])
		if String(entries[i]["name"]).begins_with("CarGriffin"):
			first = i
	if not entries.is_empty():
		picker.select(first)
		_load_vehicle(first)

func _slider(box: VBoxContainer, title: String, low: float, high: float, initial: float) -> HSlider:
	var label := Label.new()
	label.text = title
	box.add_child(label)
	var slider := HSlider.new()
	slider.min_value = low
	slider.max_value = high
	slider.step = 0.1
	slider.value = initial
	box.add_child(slider)
	return slider

func _load_vehicle(i: int) -> void:
	if i < 0 or i >= entries.size():
		return
	if is_instance_valid(current):
		remove_child(current)
		current.queue_free()
		current = null
	rig.bind_model(rig)
	var scene := load("res://" + String(entries[i]["file"])) as PackedScene
	if scene == null:
		info.text = "GLB import failed. Reimport in Godot editor."
		return
	current = scene.instantiate() as Node3D
	if current == null:
		info.text = "GLB is not a Node3D scene"
		return
	add_child(current)
	rig.bind_model(current)
	var b: Array = entries[i]["bounds"]
	var lo := Vector3(b[0][0], b[0][1], b[0][2])
	var hi := Vector3(b[1][0], b[1][1], b[1][2])
	target = (lo + hi) * 0.5
	radius = maxf(4.0, (hi - lo).length() * 1.3)
	info.text = "Wheels: %d / Doors: %d\nOriginal scale • +Z forward (reviewed)" % [rig.wheel_nodes.size(), rig.door_nodes.size()]
	door_slider.editable = not rig.door_nodes.is_empty()
	_reset()

func _reset() -> void:
	angle = 0.85
	speed_slider.value = 2.0
	steer_slider.value = 0.0
	door_slider.value = 0.0
	rig.reset_pose()

func _process(delta: float) -> void:
	if not is_instance_valid(current):
		return
	if orbit.button_pressed:
		angle += delta * 0.22
	camera.position = target + Vector3(sin(angle) * radius, radius * 0.50, cos(angle) * radius)
	camera.look_at(target, Vector3.UP)
	rig.animate_wheels(delta, speed_slider.value, deg_to_rad(steer_slider.value))
	rig.set_door_offset(deg_to_rad(door_slider.value))
