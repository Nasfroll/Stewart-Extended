# Stewart Extended v0.7.2 - visual rig helper, Godot 4.
# Mount under a Node3D and call bind_model(instance) once per imported GLB.
extends Node3D

var wheel_nodes: Array[Node3D] = []
var door_nodes: Array[Node3D] = []
var rest: Dictionary = {}
var spin_radians: float = 0.0

func bind_model(root: Node3D) -> void:
	wheel_nodes.clear()
	door_nodes.clear()
	rest.clear()
	spin_radians = 0.0
	_collect(root)

func _collect(node: Node) -> void:
	# Only the group nodes have short canonical names; mesh leaves also
	# include a 16-character source asset ID and must not be animated twice.
	if node is Node3D and not node is MeshInstance3D:
		var label := String(node.name)
		if label.begins_with("Wheel_"):
			wheel_nodes.append(node as Node3D)
			rest[node] = (node as Node3D).basis
		elif label.begins_with("Door_"):
			door_nodes.append(node as Node3D)
			rest[node] = (node as Node3D).basis
	for child in node.get_children():
		_collect(child)

func animate_wheels(delta: float, angular_speed: float, steering: float) -> void:
	spin_radians = fposmod(spin_radians + angular_speed * delta, TAU)
	for wheel in wheel_nodes:
		var steer := steering if String(wheel.name).begins_with("Wheel_F") else 0.0
		var initial: Basis = rest[wheel]
		wheel.basis = initial * Basis(Vector3.UP, steer) * Basis(Vector3.RIGHT, spin_radians)

func set_door_offset(angle: float) -> void:
	# Relative to original source pose. The short bus starts open; these
	# approximate pivots are not calibrated closed-pose hinges.
	for door in door_nodes:
		var direction := -1.0 if String(door.name).ends_with("Rear") else 1.0
		var initial: Basis = rest[door]
		door.basis = initial * Basis(Vector3.UP, angle * direction)

func reset_pose() -> void:
	spin_radians = 0.0
	for node in rest:
		if is_instance_valid(node):
			node.basis = rest[node]
