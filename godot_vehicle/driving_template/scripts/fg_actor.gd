class_name FGActor
extends CharacterBody3D
## Shared body controller for the player and NPCs. All movement is in world units.
## Original names and experimental retargets are explicitly assigned in the library.
const FaceController = preload("res://scripts/fg_face_controller.gd")
const LipController = preload("res://scripts/fg_lip_sync.gd")
@export var walk_speed: float = 1.65
@export var run_speed: float = 3.8
@export var acceleration: float = 12.0
@export var jump_speed: float = 4.5
@export var facing_offset: float = 0.0 # visual +Z is the default front; adjust if needed
@export var allow_adapted: bool = true
@export var body_radius: float = 0.0 # optional override in metres
@export var conversation_gap: float = 0.65
@export var personal_space: float = 0.28
var collision_radius: float = 0.4
var _body_height: float = 1.8
var _body_collider: CollisionShape3D
var profile: Dictionary = {}
var player_controlled: bool = false
var move_input: Vector3 = Vector3.ZERO
var wants_run: bool = false
var wants_jump: bool = false
var visual: Node3D
var animation_player: AnimationPlayer
var face: Node
var lip: Node
var ready_ok: bool = false
var _states: Dictionary = {}
var _role: String = ""
var _route: PackedVector3Array = PackedVector3Array()
var _route_index: int = 0
var _wait: float = 0.0
var _stuck: float = 0.0
var _talk_time: float = 0.0
var _talk_target: Node3D
var _gravity: float = 9.8

func configure(data: Dictionary, is_player: bool = false) -> void:
	profile = data.duplicate(true)
	player_controlled = is_player

func _ready() -> void:
	_gravity = float(ProjectSettings.get_setting("physics/3d/default_gravity", 9.8))
	collision_layer = 2 if player_controlled else 4
	collision_mask = 1 | 2 | 4 | 8
	safe_margin = 0.015
	max_slides = 6
	add_to_group("fg_actors")
	floor_snap_length = 0.25
	var path: String = str(profile.get("model", ""))
	var scene: PackedScene = load(path) as PackedScene if not path.is_empty() else null
	if scene == null:
		push_error("FGActor: cannot load " + path)
		set_physics_process(false)
		return
	visual = scene.instantiate() as Node3D
	if visual == null:
		push_error("FGActor: imported scene root is not Node3D")
		set_physics_process(false)
		return
	visual.name = "Visual"
	add_child(visual)
	visual.position.y = -float(profile.get("min_y", 0.0))
	visual.rotation.y = facing_offset
	var height: float = clampf(float(profile.get("height", 1.75)), 0.55, 3.5)
	_body_height = height
	# Full-height cylinder covers the large cartoon head as well as the torso.
	# T-pose arm span is intentionally NOT used as body width.
	collision_radius = clampf(body_radius if body_radius > 0.0 else float(profile.get("collision_radius", height * 0.25)), 0.20, 1.0)
	var cylinder := CylinderShape3D.new()
	cylinder.radius = collision_radius
	cylinder.height = maxf(height, 0.55)
	_body_collider = CollisionShape3D.new()
	_body_collider.name = "BodyCollision"
	_body_collider.shape = cylinder
	_body_collider.position.y = cylinder.height * 0.5
	add_child(_body_collider)
	var players: Array[Node] = visual.find_children("*", "AnimationPlayer", true, false)
	if not players.is_empty():
		animation_player = players[0] as AnimationPlayer
		_resolve_states()
	var tags: Array = profile.get("face_atlases", [])
	if not tags.is_empty():
		face = FaceController.new()
		face.name = "Face"
		face.set("character_root", visual)
		face.set("blink_interval", randf_range(2.6, 4.6))
		add_child(face)
		lip = LipController.new()
		lip.name = "LipSync"
		lip.set("face_controller", face)
		add_child(lip)
	ready_ok = true
	_play_role("idle")

func _resolve_states() -> void:
	var requested: Dictionary = profile.get("states", {})
	var origins: Dictionary = profile.get("state_origin", {})
	for role in requested:
		if not allow_adapted and origins.get(role) == "adapted":
			continue
		var requested_name: String = str(requested[role])
		var resolved: StringName = &""
		if animation_player.has_animation(requested_name):
			resolved = StringName(requested_name)
		else:
			# An importer may place clips in named AnimationLibraries.
			for animation_name in animation_player.get_animation_list():
				if animation_name.get_file() == requested_name:
					resolved = StringName(animation_name)
					break
		if resolved != &"":
			_states[role] = resolved
			var clip: Animation = animation_player.get_animation(resolved)
			if role in ["idle", "walk", "run"]:
				clip.loop_mode = Animation.LOOP_LINEAR
			elif role in ["jump", "talk"]:
				clip.loop_mode = Animation.LOOP_NONE
		else:
			push_warning("FGActor: missing imported clip: " + requested_name)

func has_role(role: String) -> bool:
	return _states.has(role)

func can_walk() -> bool:
	return has_role("idle") and has_role("walk")

func set_route(points: PackedVector3Array) -> void:
	_route = points
	_route_index = 0
	_wait = 0.0
	_stuck = 0.0

func go_to(point: Vector3) -> void:
	# Straight-line movement only. For city maps, pass path points from NavigationAgent3D.
	set_route(PackedVector3Array([point]))

func stop_route() -> void:
	_route.clear()
	move_input = Vector3.ZERO

func converse_with(target: Node3D, duration: float = 4.0) -> void:
	_talk_target = target
	_talk_time = maxf(0.0, duration)
	move_input = Vector3.ZERO
	if has_role("talk"):
		_play_role("talk")

func play_voice(stream: AudioStream, cue_file: String) -> bool:
	return lip != null and bool(lip.call("play_dialogue", stream, cue_file))

func _play_role(role: String) -> void:
	if animation_player == null or not has_role(role):
		return
	if _role != role or not animation_player.is_playing():
		animation_player.play(_states[role], 0.16)
		_role = role

func _face_direction(direction: Vector3, delta: float) -> void:
	if direction.length_squared() > 0.0001:
		rotation.y = lerp_angle(rotation.y, atan2(direction.x, direction.z), minf(delta * 12.0, 1.0))

func _route_input(delta: float) -> Vector3:
	if not can_walk() or _route.is_empty():
		return Vector3.ZERO
	if _wait > 0.0:
		_wait -= delta
		return Vector3.ZERO
	var d: Vector3 = _route[_route_index] - global_position
	d.y = 0.0
	if d.length() < 0.3 or _stuck > 2.5:
		_stuck = 0.0
		if _route.size() == 1:
			stop_route()
			return Vector3.ZERO
		_route_index = (_route_index + 1) % _route.size()
		_wait = randf_range(0.65, 1.6)
		return Vector3.ZERO
	return d.normalized()

func _avoid_actors(direction: Vector3, speed: float, delta: float) -> Vector3:
	# Brake only the inward component; tangential motion remains available.
	# NPCs yield to other actors rather than walking into them indefinitely.
	var result := direction
	for item in get_tree().get_nodes_in_group("fg_actors"):
		var other := item as FGActor
		if other == null or other == self or not other.ready_ok:
			continue
		if global_position.y >= other.global_position.y + other._body_height or other.global_position.y >= global_position.y + _body_height:
			continue
		var away := global_position - other.global_position
		away.y = 0.0
		var distance := away.length()
		if distance < 0.001:
			continue
		away /= distance
		var limit := collision_radius + other.collision_radius + personal_space
		var inward := -result.dot(away)
		if inward <= 0.0:
			continue
		var allowed := clampf((distance - limit) / maxf(speed * 0.28, 0.1), 0.0, 1.0)
		result += away * inward * (1.0 - allowed)
		if not player_controlled and allowed < 0.5 and _talk_time <= 0.0:
			# Deterministic side-step around someone blocking the route.
			var tangent := Vector3(-away.z, 0.0, away.x)
			result += tangent * (0.50 * (1.0 - allowed))
		# Remove already accumulated inward momentum as well as desired motion.
		var closing := -Vector3(velocity.x, 0.0, velocity.z).dot(away)
		var max_closing := maxf(0.0, (distance - limit) / maxf(delta, 0.001))
		if closing > max_closing:
			velocity += away * (closing - max_closing)
	return result.limit_length(1.0)

func _physics_process(delta: float) -> void:
	if not ready_ok:
		return
	var direction: Vector3 = move_input if player_controlled else _route_input(delta)
	direction.y = 0.0
	if direction.length_squared() > 1.0:
		direction = direction.normalized()
	if _talk_time > 0.0:
		_talk_time = maxf(0.0, _talk_time - delta)
		direction = Vector3.ZERO
		if is_instance_valid(_talk_target) and _talk_target.is_visible_in_tree():
			var toward: Vector3 = _talk_target.global_position - global_position
			toward.y = 0.0
			_face_direction(toward, delta)
			# Only the NPC backs away when a conversation starts too close.
			if not player_controlled and can_walk() and _talk_target is FGActor:
				var other := _talk_target as FGActor
				var preferred := collision_radius + other.collision_radius + conversation_gap
				if toward.length() > 0.001 and toward.length() < preferred - 0.08:
					direction = -toward.normalized() * minf(0.65, (preferred - toward.length()) * 1.5)
	elif not can_walk():
		direction = Vector3.ZERO # don't slide an unanimated character across the floor
	else:
		_face_direction(direction, delta)
	var run_now: bool = wants_run and has_role("run")
	var speed: float = run_speed if run_now else walk_speed
	direction = _avoid_actors(direction, speed, delta)
	velocity.x = move_toward(velocity.x, direction.x * speed, acceleration * delta)
	velocity.z = move_toward(velocity.z, direction.z * speed, acceleration * delta)
	if not is_on_floor():
		velocity.y -= _gravity * delta
	else:
		velocity.y = -0.05
		if player_controlled and wants_jump and has_role("jump") and _talk_time <= 0.0:
			velocity.y = jump_speed
			_play_role("jump")
	wants_jump = false
	var previous: Vector3 = global_position
	move_and_slide()
	var moved: Vector3 = global_position - previous
	moved.y = 0.0
	if not player_controlled and direction.length_squared() > 0.01:
		_stuck = _stuck + delta if moved.length() < delta * 0.08 else 0.0
	if not is_on_floor():
		if has_role("jump") and _role != "jump":
			_play_role("jump")
	elif _talk_time > 0.0:
		if moved.length() > 0.006 and direction.length_squared() > 0.01:
			_play_role("walk")
		elif _role != "talk" or animation_player == null or not animation_player.is_playing():
			_play_role("idle")
	elif moved.length() > 0.015 and direction.length_squared() > 0.01:
		_play_role("run" if run_now else "walk")
	else:
		_play_role("idle")
