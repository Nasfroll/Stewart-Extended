extends Node
## Stewart v0.5.5 audio-clock lip sync. Use a dedicated, non-looping AudioStreamPlayer.
## Assign the sibling fg_face_controller.gd node and (optionally) audio_player in Inspector.
@export var face_controller: Node
@export var audio_player: AudioStreamPlayer
@export var voice: AudioStream
@export_file("*.json") var cue_path: String
@export var autoplay: bool = false
@export_range(-0.2, 0.2, 0.005) var extra_offset: float = 0.0

var _times: PackedFloat64Array = PackedFloat64Array()
var _frames: PackedInt32Array = PackedInt32Array()
var _duration: float = 0.0
var _offset: float = 0.0
var _rest: int = 0
var _saved_mouth: int = 0
var _active: bool = false
var _last_frame: int = -1

func _ready() -> void:
	if audio_player == null:
		audio_player = AudioStreamPlayer.new()
		add_child(audio_player)
	audio_player.finished.connect(_on_finished)
	if autoplay and voice != null and not cue_path.is_empty():
		call_deferred("play_dialogue", voice, cue_path)

func _read_track(path: String) -> bool:
	var file := FileAccess.open(path, FileAccess.READ)
	if file == null:
		return false
	var parsed: Variant = JSON.parse_string(file.get_as_text())
	if not parsed is Dictionary:
		return false
	var data: Dictionary = parsed
	if data.get("format") != "stewart_lipsync_1":
		return false
	if not (data.get("duration") is float or data.get("duration") is int):
		return false
	if not (data.get("offset", 0.0) is float or data.get("offset", 0.0) is int):
		return false
	if not (data.get("rest_mouth", 0) is float or data.get("rest_mouth", 0) is int):
		return false
	var duration: float = float(data.get("duration", 0.0))
	var offset: float = float(data.get("offset", 0.0))
	var rest: int = int(data.get("rest_mouth", 0))
	var raw: Variant = data.get("cues", [])
	if not raw is Array or not is_finite(duration) or duration <= 0.0 or duration > 600.0 or not is_finite(offset) or absf(offset) > 0.201 or rest < 0 or rest > 15:
		return false
	var entries: Array = raw
	if entries.is_empty() or entries.size() > 50000:
		return false
	var times: PackedFloat64Array = PackedFloat64Array()
	var frames: PackedInt32Array = PackedInt32Array()
	var prev: float = -1.0
	for item in entries:
		if not item is Dictionary:
			return false
		var entry: Dictionary = item
		if not (entry.get("time") is float or entry.get("time") is int) or not (entry.get("mouth") is float or entry.get("mouth") is int):
			return false
		var t: float = float(entry["time"])
		var frame: float = float(entry["mouth"])
		if not is_finite(t) or t < 0.0 or t <= prev or t >= duration or not is_finite(frame) or frame != floorf(frame) or frame < 0.0 or frame > 15.0:
			return false
		times.append(t)
		frames.append(int(frame))
		prev = t
	_times = times
	_frames = frames
	_duration = duration
	_offset = offset
	_rest = rest
	return true

## Start a single audio clip and its exported mouth timeline together.
func play_dialogue(stream: AudioStream, path: String) -> bool:
	stop_dialogue()
	if stream == null or audio_player == null or face_controller == null or not face_controller.has_method("set_audio_mouth_frame") or not face_controller.has_method("has_mouth_atlas"):
		push_warning("FG Lip Sync: assign v0.5.5 face controller and voice")
		return false
	if not bool(face_controller.call("has_mouth_atlas")):
		push_warning("FG Lip Sync: character has no supported runtime mouth atlas")
		return false
	if not _read_track(path):
		push_warning("FG Lip Sync: invalid or missing JSON")
		return false
	if absf(stream.get_length() - _duration) > 0.1:
		push_warning("FG Lip Sync: audio duration does not match cue file")
		return false
	face_controller.call("stop_mouth_cues")
	_saved_mouth = int(face_controller.get("mouth_shape"))
	_last_frame = -1
	audio_player.stream = stream
	audio_player.stream_paused = false
	_active = true
	audio_player.play()
	_show_at(0.0)
	return true

func _show_at(seconds: float) -> void:
	var t: float = seconds + _offset + extra_offset
	var frame: int = _rest
	if t >= 0.0 and t < _duration and not _times.is_empty():
		# upper_bound: seek and normal playback use the same binary search.
		var lo: int = 0
		var hi: int = _times.size()
		while lo < hi:
			var mid: int = (lo + hi) >> 1
			if _times[mid] <= t:
				lo = mid + 1
			else:
				hi = mid
		if lo > 0:
			frame = _frames[lo - 1]
	if frame != _last_frame:
		face_controller.call("set_audio_mouth_frame", frame)
		_last_frame = frame

func _process(_delta: float) -> void:
	if not _active or not is_instance_valid(audio_player):
		return
	if not is_instance_valid(face_controller):
		stop_dialogue()
		return
	if audio_player.stream_paused:
		return
	if not audio_player.playing:
		stop_dialogue()
		return
	# Audio device clock, corrected for the time since mix and output latency.
	var position: float = audio_player.get_playback_position() + AudioServer.get_time_since_last_mix() * audio_player.pitch_scale - AudioServer.get_output_latency() * audio_player.pitch_scale
	_show_at(maxf(0.0, position))

func pause_dialogue(paused: bool = true) -> void:
	if _active:
		audio_player.stream_paused = paused

func seek_dialogue(seconds: float) -> void:
	if _active:
		var position: float = clampf(seconds, 0.0, _duration)
		if position >= _duration:
			stop_dialogue()
			return
		audio_player.seek(position)
		_show_at(position)

func stop_dialogue() -> void:
	if is_instance_valid(audio_player):
		audio_player.stop()
		audio_player.stream_paused = false
	if _active and is_instance_valid(face_controller):
		face_controller.call("set_audio_mouth_frame", _saved_mouth)
	_active = false
	_last_frame = -1

func _on_finished() -> void:
	stop_dialogue()
