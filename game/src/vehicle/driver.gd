class_name Driver
extends Node
## Turns player input into what the car and the shift do.

var shift: Shift
var car: PlayerCar
var active := true
var turned := false             # steering has been held far enough to cancel the blinker
signal camera
signal map
signal pause


func _physics_process(dt: float) -> void:
	if car == null or not shift.ready_to_drive:
		return
	if not active or shift.busy:
		car.throttle = 0.0
		car.brake = 1.0 if absf(car.speed) > 0.2 or shift.busy else 0.0
		return
	car.throttle = Controls.pedal("throttle", car.throttle, dt)
	car.brake = Controls.pedal("brake", car.brake, dt)
	car.steer = Controls.steering(dt, absf(car.speed))
	car.handbrake = Input.is_action_pressed("handbrake")
	if car.gear in [PlayerCar.Gear.P, PlayerCar.Gear.N] and car.throttle > 0.05:
		car.gear = PlayerCar.Gear.D
	if Settings.auto_blinker and car.blinker in [-1, 1]:
		var a := car.steer * car.blinker
		if a > 0.28:
			turned = true
		elif turned and a < 0.06:
			turned = false
			car.blinker = 0
	_feedback()


## Road feel through the DualSense motors.
func _feedback() -> void:
	if car.slip > 0.25:
		Controls.rumble(car.slip * 0.5, 0.0, 0.06)
	var v := absf(car.speed)
	if car.on_ground and absf(shift.loc.off) > shift.city.graph.kerb(shift.loc.way) - 0.7 and v > 3.0 and shift.loc.way >= 0:
		Controls.rumble(0.15, 0.25, 0.06)


func _unhandled_input(e: InputEvent) -> void:
	if car == null or not shift.ready_to_drive or e.is_echo():
		return
	if e.is_action_pressed("pause"):
		pause.emit()
		return
	if e.is_action_pressed("map"):
		map.emit()
		return
	if not active:
		return
	if e.is_action_pressed("gear"):
		if absf(car.speed) < 2.0:
			car.gear = PlayerCar.Gear.R if car.gear != PlayerCar.Gear.R else PlayerCar.Gear.D
			Audio.play("tick", -8.0)
	elif e.is_action_pressed("park"):
		if absf(car.speed) < 1.0:
			car.gear = PlayerCar.Gear.P if car.gear != PlayerCar.Gear.P else PlayerCar.Gear.D
	elif e.is_action_pressed("lights"):
		car.head = (car.head + 1) % 3
		Audio.play("tick", -6.0)
	elif e.is_action_pressed("blink_left"):
		car.blinker = 0 if car.blinker == -1 else -1
		turned = false
	elif e.is_action_pressed("blink_right"):
		car.blinker = 0 if car.blinker == 1 else 1
		turned = false
	elif e.is_action_pressed("hazard"):
		car.blinker = 0 if car.blinker == 2 else 2
	elif e.is_action_pressed("camera"):
		camera.emit()
	elif e.is_action_pressed("door"):
		shift.press_door()
	elif e.is_action_pressed("meter"):
		shift.press_meter()
	elif e.is_action_pressed("off_duty"):
		shift.toggle_duty()
	elif e.is_action_pressed("accept"):
		shift.interact()
	elif e.is_action_pressed("reject"):
		shift.reject()
	elif e.is_action_pressed("reset_car"):
		shift.tow()
	elif e.is_action_pressed("mouse_steer"):
		Settings.mouse_steer = not Settings.mouse_steer
		Controls.mouse_wheel = 0.0
		shift.notice.emit(Settings.t("鼠标转向：", "マウス操舵: ") + ("ON" if Settings.mouse_steer else "OFF"), "info")
