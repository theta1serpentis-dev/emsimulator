using Godot;

namespace EMSimulator;

/// <summary>
/// Camera with fly, look, orbit, pan and zoom controls.
///
/// The camera keeps a pivot point straight ahead at PivotDistance. Looking and flying move the
/// pivot with the camera; orbiting swings the camera around the pivot; panning slides both.
///
///   hold RMB + mouse       look around          WASD / E Q   fly, up / down (Shift 3x)
///   RMB + wheel            fly speed            wheel        zoom toward the cursor
///   LMB drag               orbit the pivot      Alt+LMB / MMB drag   pan
/// </summary>
public partial class CameraController : Camera3D
{
    public float Speed = 2.0f;           // fly speed, world units (metres on the Radio preset) per second
    public float PivotDistance = 8.0f;

    private const float LookSensitivity = 0.003f;
    private const float OrbitSensitivity = 0.006f;
    private float _yaw;
    private float _pitch;
    private bool _looking, _orbiting, _panning;

    private Vector3 Forward => -Basis.Z;
    public Vector3 Pivot => Position + Forward * PivotDistance;

    /// <summary>Places the camera so the whole box (of the given size) is in view, pivot at its centre.</summary>
    public void Frame(Vector3 centre, float boxSize)
    {
        PivotDistance = boxSize * 1.75f;  // the whole box, ruler included, fits a 60 degree view
        SetAngles(0f, -0.18f);
        Position = centre - Forward * PivotDistance;
    }

    public void OrbitBy(float yaw, float pitch)
    {
        Vector3 pivot = Pivot;
        SetAngles(_yaw + yaw, _pitch + pitch);
        Position = pivot - Forward * PivotDistance;
    }

    private void SetAngles(float yaw, float pitch)
    {
        _yaw = yaw;
        _pitch = Mathf.Clamp(pitch, -1.55f, 1.55f);
        Rotation = new Vector3(_pitch, _yaw, 0);
    }

    public override void _UnhandledInput(InputEvent @event)
    {
        if (@event is InputEventMouseButton button)
            HandleButton(button);
        else if (@event is InputEventMouseMotion motion)
            HandleMotion(motion);
    }

    private void HandleButton(InputEventMouseButton button)
    {
        switch (button.ButtonIndex)
        {
            case MouseButton.Right:
                _looking = button.Pressed;
                // Captured mode hides the cursor and gives unlimited relative mouse motion.
                Input.MouseMode = _looking ? Input.MouseModeEnum.Captured : Input.MouseModeEnum.Visible;
                break;
            case MouseButton.Left:
                _panning = button.Pressed && button.AltPressed;
                _orbiting = button.Pressed && !button.AltPressed;
                break;
            case MouseButton.Middle:
                _panning = button.Pressed;
                break;
            case MouseButton.WheelUp when button.Pressed:
                if (_looking) Speed = Mathf.Min(Speed * 1.25f, 50f);
                else ZoomTowardCursor(button.Position, 0.15f);
                break;
            case MouseButton.WheelDown when button.Pressed:
                if (_looking) Speed = Mathf.Max(Speed / 1.25f, 0.05f);
                else ZoomTowardCursor(button.Position, -0.18f);
                break;
        }
    }

    private void HandleMotion(InputEventMouseMotion motion)
    {
        Vector2 d = motion.Relative;
        if (_looking)
            SetAngles(_yaw - d.X * LookSensitivity, _pitch - d.Y * LookSensitivity);
        else if (_orbiting)
            OrbitBy(-d.X * OrbitSensitivity, -d.Y * OrbitSensitivity);
        else if (_panning)
        {
            // Move in the screen plane; scaled so the point under the pivot follows the mouse.
            float scale = PivotDistance * 0.0012f;
            Position += (-Basis.X * d.X + Basis.Y * d.Y) * scale;
        }
    }

    // Moves along the ray under the cursor by a fraction of the pivot distance (negative = away).
    private void ZoomTowardCursor(Vector2 screenPosition, float fraction)
    {
        Vector3 ray = ProjectRayNormal(screenPosition);
        float amount = fraction * PivotDistance;
        Position += ray * amount;
        PivotDistance = Mathf.Max(0.05f, PivotDistance - amount * ray.Dot(Forward));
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
