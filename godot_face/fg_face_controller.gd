extends Node
## Attach to a child of a v0.5.4 Godot-runtime-UV exported character.
## Each instance gets independent material overrides; original animations stay untouched.
@export var character_root: Node3D
@export_range(0, 15) var mouth_shape: int = 0
@export_range(0, 15) var eyelid_shape: int = 0
@export var gaze: Vector2 = Vector2.ZERO
@export var auto_blink: bool = true
@export_range(1.0, 8.0) var blink_interval: float = 3.5
var _mouth: Array[BaseMaterial3D] = []
var _lid: Array[BaseMaterial3D] = []
var _pupil: Array[BaseMaterial3D] = []
var _elapsed: float = 0.0
var _cues: Array[Vector2] = [] # x = seconds, y = atlas frame
var _cue_time: float = 0.0
var _cue_index: int = 0
var _cue_duration: float = 0.0
var _speaking: bool = false
var _previous_mouth: int = 0

func _ready() -> void:
	if character_root == null:
		character_root = get_parent() as Node3D
	if character_root == null:
		push_warning("FG Face: assign character_root")
		set_process(false)
		return
	_collect(character_root)
	if _mouth.is_empty() and _lid.is_empty() and _pupil.is_empty():
		push_warning("FG Face: no tagged atlas materials (bone-only character or older GLB)")
	_apply()

func _collect(node: Node) -> void:
	if node is MeshInstance3D:
		var mesh_node := node as MeshInstance3D
		if mesh_node.mesh != null:
			for i in mesh_node.mesh.get_surface_count():
				var original := mesh_node.get_active_material(i) as BaseMaterial3D
				if original == null:
					continue
				var tag := original.resource_name.to_upper()
				if not tag.begins_with("FGFACE_"):
					continue
				var local := original.duplicate() as BaseMaterial3D
				local.texture_repeat = true
				mesh_node.set_surface_override_material(i, local)
				if tag.begins_with("FGFACE_MOUTH_"):
					_mouth.append(local)
				elif tag.begins_with("FGFACE_LID_"):
					_lid.append(local)
				elif tag.begins_with("FGFACE_PUPIL_"):
					_pupil.append(local)
	for child in node.get_children():
		_collect(child)

func _apply() -> void:
	var lid := clampi(eyelid_shape, 0, 15)
	if auto_blink and _elapsed >= maxf(1.0, blink_interval) - 0.12:
		lid = 15
	for mat in _mouth:
		mat.uv1_offset = Vector3(float(clampi(mouth_shape, 0, 15)) / 16.0, 0, 0)
	for mat in _lid:
		mat.uv1_offset = Vector3(float(lid) / 16.0, 0, 0)
	for mat in _pupil:
		mat.uv1_offset = Vector3(-clampf(gaze.x, -1, 1) * 0.15, clampf(gaze.y, -1, 1) * 0.15, 0)

func _process(delta: float) -> void:
	_elapsed = fposmod(_elapsed + delta, clampf(blink_interval, 1.0, 8.0))
	if _speaking:
		_cue_time += delta
		while _cue_index < _cues.size() and _cues[_cue_index].x <= _cue_time:
			mouth_shape = int(_cues[_cue_index].y)
			_cue_index += 1
		if _cue_time >= _cue_duration:
			stop_mouth_cues()
	_apply()

func set_expression(mouth: int, lid: int, look: Vector2 = Vector2.ZERO) -> void:
	stop_mouth_cues()
	mouth_shape = clampi(mouth, 0, 15)
	eyelid_shape = clampi(lid, 0, 15)
	gaze = look.clamp(Vector2(-1, -1), Vector2(1, 1))
	_apply()

## Play a manually prepared, time-sorted mouth cue list.
## Example: [Vector2(0, 3), Vector2(0.15, 8), Vector2(0.3, 0)], duration 0.5.
## Not phoneme recognition; call alongside audio playback if desired.
func play_mouth_cues(cues: Array[Vector2], duration: float) -> bool:
	if cues.is_empty() or not is_finite(duration) or duration <= 0.0:
		return false
	var previous := -1.0
	for cue in cues:
		if not cue.is_finite() or cue.x < 0.0 or cue.x < previous or cue.x >= duration or cue.y < 0.0 or cue.y > 15.0 or cue.y != floor(cue.y):
			return false
		previous = cue.x
	stop_mouth_cues()
	_previous_mouth = mouth_shape
	_cues.assign(cues)
	_cue_time = 0.0
	_cue_index = 0
	_cue_duration = duration
	_speaking = true
	return true

func stop_mouth_cues() -> void:
	if _speaking:
		mouth_shape = _previous_mouth
	_speaking = false
	_cues.clear()

## Used by the audio-clock lip-sync component; does not change eye or body pose.
func set_audio_mouth_frame(frame: int) -> void:
	mouth_shape = clampi(frame, 0, 15)
	_apply()

func has_mouth_atlas() -> bool:
	return not _mouth.is_empty()
