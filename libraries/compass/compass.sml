(* Compass: where the top edge of a micro:bit V2 points, by the chip inside it that feels how
   the board is held and the magnetic field, an LSM303AGR.  Each of the two has an address
   of its own on the bus INTERNAL: 0x19 and 0x1E. *)
structure Compass :> sig
  (* A board's compass, with what it has learned. *)
  type compass

  (* The sensor of motion and that of the field, as main takes them.  Nothing was learned
     yet. *)
  val start : I2c.device * I2c.device -> compass

  (* Where the top edge points on a map, whether the board is held flat or not: in whole
     degrees from the magnetic north to the right, 0 to 359, so 90 is the east.  The metal
     and the magnets of the board are a field of their own, which each call learns a little
     better from how the board was turned since the last one: a program calls it some ten
     times a second.

     NONE: the board was not turned enough yet, in every direction; or its top edge points
     nearly straight up or down; or it is shaken; or a strong magnet is near, where a weak
     one bends the needle; or a sensor does not answer, which a line of the log says once,
     and each call then starts both sensors again, in a twentieth of a second. *)
  val heading : compass -> int option
end = struct
  (* The numbers of both sensors are by the axes that the part's maker draws on it, which
     are the same for both.  In a micro:bit x points to the left edge, y to the bottom edge
     and z out of the back, so what is read is the reverse of what acts to the right, to the
     top and out of the LEDs.  These three are left-handed: a formula for the other kind
     would mirror the needle. *)
  type vector = int * int * int

  fun both (f : local (int * int -> int), (x, y, z) : vector, (x', y', z') : vector) : vector =
    (f (x, x'), f (y, y'), f (z, z'))
  fun plus (a, b) = both (fn (part, other) => part + other, a, b)
  fun minus (a, b) = both (fn (part, other) => part - other, a, b)

  (* Products of two readings, whose sum can need more than 32 bits. *)
  fun dot ((x, y, z) : vector, (x', y', z') : vector) =
    let fun product (a, b) = Int.toLarge a * Int.toLarge b
    in product (x, x') + product (y, y') + product (z, z') end
  fun square vector = dot (vector, vector)

  (* ---- The board's own field ---- *)

  (* A field is in counts of the part, each 1.5 thousandths of a gauss.  The earth's has
     between 150 and 450 of them, as strong in one position of the board as in another.  So
     any two readings are equally far from the board's own field: it is on the plane that
     stands in the middle between them.  Each reading that is far enough from the last one
     that was used moves the guess to their plane, the shortest way.

     The guess is trusted for what the moves since the last large one say: how many they
     were, up to enough of them, and the least and the most of each axis of the readings
     since then.  A large move is a guess that was wrong, or a magnet that came or went. *)
  datatype learned = Learned of {own : vector, last : vector, least : vector, most : vector, small : int}

  val far : i64 = 133      (* a fifth of a gauss: two that are closer say little *)
  val close : i64 = 53
  val enough = 8

  fun learn (Learned {own, last, least, most, small}, field) =
    let
      val way = minus (field, last)
      val distance = square way
      val isFar = distance >= far * far
      (* Twice as far along the way as the guess has to go, times the way's length. *)
      val beside = dot (minus (plus (field, last), plus (own, own)), way)
      fun part along = Int.fromLarge (Int.toLarge along * beside div (2 * distance))
      val (x, y, z) = way
      val move = if isFar then (part x, part y, part z) else (0, 0, 0)
      val isSmall = square move <= close * close
      val (least, most) = if isSmall then (least, most) else (field, field)
    in
      Learned
      { own = plus (own, move)
      , last = if isFar then field else last
      , least = both (Int.min, least, field)
      , most = both (Int.max, most, field)
      , small = if not isFar then small else if isSmall then Int.min (enough, small + 1) else 0 }
    end

  (* Whether the guess is good, by what it leaves of a field.  Readings all around the
     board's own field spread over twice the strength of the earth's, along each axis: five
     quarters have to be there.  A magnet beside the board leaves too strong a field. *)
  fun isKnown (Learned {least, most, small, ...}, earths) =
    let
      val (x, y, z) = minus (most, least)
      fun isWide spread = 16 * Int.toLarge spread * Int.toLarge spread >= 25 * square earths
    in
      small = enough andalso isWide x andalso isWide y andalso isWide z
    end

  (* ---- The direction ---- *)

  (* The angle whose tangent is the quotient of two numbers, in degrees, where 0 <= part <= whole
     and 0 < whole: a curve that is less than a third of a degree beside it. *)
  fun angle (part : i64, whole : i64) =
    let val t = I64.toInt (part * 1024 div whole)
    in (t * (45 * 1024 + 16 * (1024 - t)) + 524288) div 1048576 end

  (* In counts: a field that is weaker than this along the map, or a top edge that points so
     steeply that so little of it is left, points nowhere. *)
  val weakest : i64 = 40

  (* Beside a board at rest, in hundredths of the square of g: of seven to thirteen tenths of
     g.  A board that is shaken or falls does not feel which way is down. *)
  val (leastPull, mostPull) : i64 * i64 = (49, 169)

  (* The top edge's way on a map.  What the field has of the way north along that edge is its
     part along the edge, without what is there of its part along the pull: this is `north`.
     The way east is at right angles to the field and to the pull, so what that edge has of it
     is a part of the product of these two: `east`.  Both are in thousandths of a count, by
     the pull of a board at rest. *)
  fun direction (pull as (pullX, pullY, pullZ) : vector, earths as (x, y, z) : vector) =
    let
      val g = Int.toLarge Lsm303agr.g
      val strength = square pull
      val north = (dot (earths, pull) * Int.toLarge pullY - Int.toLarge y * strength) div g
      val east = Int.toLarge (z * pullX - x * pullZ)
      val (toNorth, toEast) = (abs north, abs east)
      val isAtRest = 100 * strength >= leastPull * g * g andalso 100 * strength <= mostPull * g * g
    in
      if not isAtRest orelse north * north + east * east <= weakest * weakest * g * g then NONE
      else
        let
          val beside = if toEast <= toNorth then angle (toEast, toNorth) else 90 - angle (toNorth, toEast)
          val fromNorth = if north < 0 then 180 - beside else beside
        in
          SOME ((if east < 0 then ~fromNorth else fromNorth) mod 360)
        end
    end

  (* ---- The sensors ---- *)

  val identity = 0wx4F : u8

  (* The 0x80 beside a register's number has the part go on to the next one with each byte. *)
  val settings = 0wxE0 : u8      (* from register 0x60 on, three of them *)

  (* A hundred measurements a second with the temperature compensated, as the sheet asks; the
     part's own error canceled and less noise; and the two bytes of a number from one
     measurement. *)
  val measuring = 0wx8C0310 : u32

  fun startField part =
    let
      val* () = Registers.read (part, identity, 1, fn reply =>
        case reply of <<0x40:u8>> => SOME () | _ => NONE)
      val* () = Registers.exchange
        (part, 0, fn room => Buffer.buildInto (room, <<settings:u8, measuring:u24be>>),
         fn _ => SOME ())
    in
      (* The first number is there after 9.4 thousandths of a second and one measurement. *)
      Process.sleep (Time.fromMilliseconds 20);
      Ok ()
    end

  (* The settings, five registers that say nothing here, and the field.  Settings that are
     not those of the start are what a loss of power leaves. *)
  fun readField part =
    Registers.read (part, settings, 14, fn reply =>
      case reply of
        <<^measuring:u24be, _:bytes(5), x:i16le, y:i16le, z:i16le>> =>
          SOME (I16.toInt x, I16.toInt y, I16.toInt z)
      | _ => NONE)

  datatype compass = Compass of
    { motion : I2c.device, magnet : I2c.device
    , started : Lsm303agr.started option ref
    , learned : learned option ref
    , isSaid : bool ref }

  fun start (motion, magnet) =
    Compass {motion = motion, magnet = magnet, started = ref NONE, learned = ref NONE, isSaid = ref false}

  (* How the board is pulled, and the field around it. *)
  fun readBoth {motion, magnet, started} =
    let
      val* sensor =
        case !started of
          SOME sensor => Ok sensor
        | NONE => let val* sensor = Lsm303agr.start motion
                      val* () = startField magnet
                  in Ok sensor end
      val () = started := SOME sensor
      val* {x, y, z} = Lsm303agr.read sensor
      val* field = readField magnet
    in
      Ok ((x, y, z), field)
    end

  fun heading (Compass {motion, magnet, started, learned, isSaid}) =
    case readBoth {motion = motion, magnet = magnet, started = started} of
      Err error =>
        ( if !isSaid then () else Log.line (Lsm303agr.explain error)
        ; isSaid := true
        ; started := NONE
        ; NONE )
    | Ok (pull, field) =>
        let
          val known = case !learned of
            SOME learned => learned
          | NONE => Learned {own = (0, 0, 0), last = field, least = field, most = field, small = 0}
          val now as Learned {own, ...} = learn (known, field)
          val earths = minus (field, own)
        in
          isSaid := false;
          learned := SOME now;
          if isKnown (now, earths) then direction (pull, earths) else NONE
        end
end
