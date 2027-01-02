namespace UE5DumpUI.Helpers;

/// <summary>
/// [FLY-REPORTS-WISH] The Fly card's words for collision, from what the DLL read on the pawn (<c>FlyStatus.Collision</c>:
/// 1 on, 0 off, -1 not read) rather than what the noclip checkbox asked for. A pawn class without
/// SetActorEnableCollision, or a call the game thread never ran, leaves the pawn colliding under a noclip request.
/// </summary>
public static class FlyText
{
    internal const string KeyNoclipNotApplied = "str.TP.FlyNoclipNotApplied";
    internal const string KeyCollisionNotRestored = "str.TP.FlyCollisionNotRestored";
    internal const string KeyCollisionOn = "str.TP.FlyCollisionOn";
    internal const string KeyCollisionOff = "str.TP.FlyCollisionOff";
    internal const string KeyAlreadyFlying = "str.TP.FlyAlreadyFlying";

    internal const string KeyNoWorld = "str.TP.FlyNoWorld";
    internal const string KeyNoPawn = "str.TP.FlyNoPawn";
    internal const string KeyNotRecognized = "str.TP.FlyNotRecognized";
    internal const string KeyNoMovement = "str.TP.FlyNoMovement";

    /// <summary>[FLY-CARD-IN-FORCE-2027-01-01] Why there is nothing to fly, from <c>FlyStatus.Code</c> (Dunste::FlyResult).
    /// </summary>
    public static string WhyNot(int code) => code switch
    {
        -1 => AobMakerStatus.Say(KeyNoWorld, "no world found yet: connect and scan, then enter gameplay"),
        -3 => AobMakerStatus.Say(KeyNoPawn, "no pawn: enter gameplay first"),
        -4 => AobMakerStatus.Say(KeyNotRecognized, "this pawn's movement fields were not recognized"),
        _ => AobMakerStatus.Say(KeyNoMovement, "no CharacterMovement on this pawn"),
    };

    /// <summary><see cref="WhyNot"/> as a sentence of its own.</summary>
    public static string WhyNotLine(int code)
    {
        string why = WhyNot(code);
        return why.Length == 0 ? why : char.ToUpperInvariant(why[0]) + why[1..] + ".";
    }

    /// <summary>EMovementMode's MOVE_Flying.</summary>
    internal const int MoveFlying = 5;

    /// <summary>The readout while Fly is off over a pawn that flies anyway: the game's own flight, or what a Fly just
    /// turned off leaves until the pawn lands. There is nothing to take off from.</summary>
    public static string AlreadyFlying(int mode, int collision)
        => AobMakerStatus.Say(KeyAlreadyFlying,
            "Fly is off, but the pawn is already in flying mode (MovementMode = {0}{1}): the game's own flight, or a Fly that has not landed yet.",
            mode, CollisionClause(collision));

    /// <summary>The enable line's mode word: the one asked for when the pawn reads that way, else the request and what
    /// happened -- in both directions, as a pawn an earlier noclip left not colliding can stay so when its restore is
    /// refused. -1 (an older DLL) keeps the requested word.</summary>
    public static string ModeWord(bool noclipAsked, int collision)
        => noclipAsked
            ? (collision == 1 ? AobMakerStatus.Say(KeyNoclipNotApplied, "noclip asked, collision still on") : "noclip")
            : (collision == 0 ? AobMakerStatus.Say(KeyCollisionNotRestored, "noclip off, collision still off") : "collision");

    /// <summary>Does the collision read on the pawn agree with the noclip request? An unread collision (-1, or an older
    /// DLL) has nothing to wait for.</summary>
    public static bool CollisionAgrees(bool noclipAsked, int collision)
        => collision < 0 || collision == (noclipAsked ? 0 : 1);

    /// <summary>The readout's clause, or "" when the collision was not read.</summary>
    public static string CollisionClause(int collision) => collision switch
    {
        1 => AobMakerStatus.Say(KeyCollisionOn, ", collision on"),
        0 => AobMakerStatus.Say(KeyCollisionOff, ", collision off"),
        _ => "",
    };
}
