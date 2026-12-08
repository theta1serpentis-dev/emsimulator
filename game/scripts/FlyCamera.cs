using Godot;

namespace EMSimulator;

/// <summary>
/// Free-fly camera: hold right mouse button to look around, WASD to fly, E/Q up/down,
/// Shift for 3x speed, mouse wheel while holding the right button changes fly speed.
/// </summary>
public partial class FlyCamera : Camera3D
{
    public float Speed = 2.0f;  // world units (metres on the Radio preset) per second
    private const float MouseSensitivity = 0.003f;
    private float _yaw;
    private float _pitch;
    private bool _looking;

    public override void _UnhandledInput(InputEvent @event)
    {
        if (@event is InputEventMouseButton button)
        {
            if (button.ButtonIndex == MouseButton.Right)
            {
                _looking = button.Pressed;
                if (_looking)
                {
                    // Start from the current orientation (it may have been set by LookAt).
                    _yaw = Rotation.Y;
                    _pitch = Rotation.X;
                }
                // Captured mode hides the cursor and gives unlimited relative mouse motion.
                Input.MouseMode = _looking ? Input.MouseModeEnum.Captured : Input.MouseModeEnum.Visible;
            }
            else if (_looking && button.Pressed && button.ButtonIndex == MouseButton.WheelUp)
                Speed = Mathf.Min(Speed * 1.25f, 50f);
            else if (_looking && button.Pressed && button.ButtonIndex == MouseButton.WheelDown)
                Speed = Mathf.Max(Speed / 1.25f, 0.05f);
        }
        else if (@event is InputEventMouseMotion motion && _looking)
        {
            _yaw -= motion.Relative.X * MouseSensitivity;
            _pitch = Mathf.Clamp(_pitch - motion.Relative.Y * MouseSensitivity, -1.55f, 1.55f);
            Rotation = new Vector3(_pitch, _yaw, 0);
        }
    }

    public override void _Process(double delta)
    {
        Vector3 move = Vector3.Zero;
        if (Input.IsKeyPressed(Key.W)) move += Vector3.Forward;
        if (Input.IsKeyPressed(Key.S)) move += Vector3.Back;
        if (Input.IsKeyPressed(Key.A)) move += Vector3.Left;
        if (Input.IsKeyPressed(Key.D)) move += Vector3.Right;
        if (Input.IsKeyPressed(Key.E)) move += Vector3.Up;
        if (Input.IsKeyPressed(Key.Q)) move += Vector3.Down;
        if (move == Vector3.Zero) return;

        float speed = Speed * (Input.IsKeyPressed(Key.Shift) ? 3f : 1f);
        // Forward/left/right follow where the camera looks; up/down stay vertical.
        Vector3 horizontal = Basis * new Vector3(move.X, 0, move.Z);
        Vector3 direction = horizontal + new Vector3(0, move.Y, 0);
        Position += direction.Normalized() * speed * (float)delta;
    }
}
