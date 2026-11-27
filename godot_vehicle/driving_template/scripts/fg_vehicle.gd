class_name FGVehicle
extends VehicleBody3D
## Arcade prototype. GLB source axes +Y up, +Z forward. All physics uses metres.
var profile: Dictionary = {}
var model: Node3D
var wheels: Array[VehicleWheel3D] = []
var doors: Array[Node3D] = []
var door_rest: Dictionary = {}
var door_target: float = 0.0
var occupied: bool = false
var ready_ok: bool = false
var throttle: float = 0.0
var turn: float = 0.0
var handbrake: bool = false
var body_size: Vector3 = Vector3.ONE
var body_center: Vector3 = Vector3.ZERO
var visual_offset: Vector3 = Vector3.ZERO
var model_scale: float = 0.8
var start_position: Vector3
var start_rotation: float

func configure(data: Dictionary) -> void:
	profile = data.duplicate(true)

func vec(a: Array) -> Vector3:
	return Vector3(float(a[0]), float(a[1]), float(a[2]))

func _ready() -> void:
	collision_layer = 8
	collision_mask = 1 | 2 | 4 | 8
	mass = float(profile.get("mass", 1500))
	model_scale = float(profile.get("scale", 0.8))
	var scene := load("res://" + str(profile["file"])) as PackedScene
	if scene == null:
		push_error("FGVehicle: missing GLB")
		return
	model = scene.instantiate() as Node3D
	if model == null:
		return
	# Low origin and centered longitudinally; leave wheels free of body collider.
	var lo := vec(profile["body_bounds"][0]) * model_scale
	var hi := vec(profile["body_bounds"][1]) * model_scale
	visual_offset = Vector3(-0.5 * (lo.x + hi.x), -0.5, -0.5 * (lo.z + hi.z))
	model.scale = Vector3.ONE * model_scale
	model.position = visual_offset
	add_child(model)
	body_size = hi - lo
	body_size.x *= 0.92
	body_size.z *= 0.96
	var bottom := maxf(lo.y, 0.38)
	body_size.y = maxf(hi.y - bottom, 0.25)
	body_center = Vector3(0, (bottom + hi.y) * 0.5 + visual_offset.y, 0)
	var collider := CollisionShape3D.new()
	var box := BoxShape3D.new()
	box.size = body_size
	collider.shape = box
	collider.position = body_center
	add_child(collider)
	if not bool(profile.get("drivable", false)):
		# A detached trailer is scenery until hitch physics is implemented.
		position.y = -visual_offset.y - float(profile["bounds"][0][1]) * model_scale
		freeze = true
		start_position = position
		start_rotation = rotation.y
		ready_ok = true
		return
	var axle_data: Array = profile["axles"]
	var spring := clampf(body_size.z * 0.025, 0.13, 0.30)
	for data in axle_data:
		var center := vec(data["center"]) * model_scale + visual_offset
		var wheel := VehicleWheel3D.new()
		wheel.name = "PhysicsWheel_%02d" % wheels.size()
		wheel.position = center + Vector3.UP * spring
		wheel.wheel_radius = float(data["radius"]) * model_scale
		wheel.wheel_rest_length = spring
		wheel.suspension_travel = spring * 2.0
		wheel.suspension_stiffness = 28.0
		wheel.suspension_max_force = mass * 9.8 * 2.5 / maxf(float(axle_data.size()), 1.0)
		wheel.damping_compression = 0.9
		wheel.damping_relaxation = 0.88
		wheel.wheel_friction_slip = 1.5
		wheel.wheel_roll_influence = 0.12
		wheel.use_as_steering = bool(data["steer"])
		wheel.use_as_traction = not wheel.use_as_steering
		add_child(wheel)
		wheels.append(wheel)
		for member in data["members"]:
			var part := model.find_child(str(member["name"]), true, false) as Node3D
			if part == null:
				push_error("FGVehicle: missing wheel node " + str(member["name"]))
				return
			# GLB wheel group contains original geometry relative to its own pivot.
			part.reparent(wheel, false)
			part.transform = Transform3D(Basis.IDENTITY.scaled(Vector3.ONE * model_scale), (vec(member["center"]) - vec(data["center"])) * model_scale)
	for label in profile["doors"]:
		var door := model.find_child(str(label), true, false) as Node3D
		if door != null:
			doors.append(door)
			door_rest[door] = door.basis
	start_position = position
	start_rotation = rotation.y
	brake = mass * 0.045
	freeze = not bool(profile.get("drivable", false))
	ready_ok = true

func speed_kmh() -> float:
	return linear_velocity.length() * 3.6

func _physics_process(delta: float) -> void:
	if not ready_ok or freeze:
		return
	var forward_speed := linear_velocity.dot(global_basis.z.normalized())
	var target_steer := turn * lerpf(0.48, 0.14, clampf(absf(forward_speed) / 22.0, 0.0, 1.0)) if occupied else 0.0
	steering = move_toward(steering, target_steer, delta * 2.8)
	engine_force = 0.0
	brake = mass * 0.045 if not occupied else mass * 0.0005
	if occupied:
		if handbrake:
			brake = mass * 0.06
		elif throttle * forward_speed < -0.6:
			brake = mass * 0.035
		elif absf(throttle) > 0.1 and ((throttle > 0.0 and forward_speed < 22.0) or (throttle < 0.0 and forward_speed > -6.0)):
			var powered := 0
			for wheel in wheels:
				if wheel.use_as_traction:
					powered += 1
			engine_force = throttle * mass * 3.5 / maxf(float(powered), 1.0)
	for door in doors:
		var initial: Basis = door_rest[door]
		var sign_value := -1.0 if String(door.name).ends_with("Rear") else 1.0
		var desired := initial * Basis(Vector3.UP, door_target * sign_value)
		door.basis = door.basis.slerp(desired, minf(delta * 6.0, 1.0))

func toggle_doors() -> void:
	door_target = 0.0 if absf(door_target) > 0.1 else deg_to_rad(35.0)

func reset_vehicle() -> void:
	global_transform = Transform3D(Basis(Vector3.UP, start_rotation), start_position)
	linear_velocity = Vector3.ZERO
	angular_velocity = Vector3.ZERO
	engine_force = 0.0
	steering = 0.0
	sleeping = false

func interaction_distance(point: Vector3) -> float:
	var local := to_local(point) - body_center
	var half := body_size * 0.5
	return Vector2(maxf(absf(local.x) - half.x, 0.0), maxf(absf(local.z) - half.z, 0.0)).length()

func exit_positions(radius: float) -> Array[Vector3]:
	var result: Array[Vector3] = []
	for side in [1.0, -1.0]:
		for z in [body_size.z * 0.18, -body_size.z * 0.18]:
			result.append(to_global(Vector3(side * (body_size.x * 0.5 + radius + 0.55), 0.0, z)))
	result.append(to_global(Vector3(0, 0, -body_size.z * 0.5 - radius - 0.55)))
	return result
