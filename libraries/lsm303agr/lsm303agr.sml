(* Lsm303agr: the motion sensor of that name, on an I2C bus.  Its address is 0x19.  A
   micro:bit V2 has one inside, on the bus INTERNAL.  The compass in the same chip has an
   address of its own and is not read here. *)
structure Lsm303agr :> sig
  (* The sensor on its bus, as main takes it. *)
  type sensor = I2c.device

  (* A sensor that was started. *)
  type started

  datatype error = datatype Registers.error

  (* One g, as a reading counts it: 1000, so it counts in thousandths. *)
  val g : int

  (* Asks the part who it is and sets it up, which takes a fiftieth of a second.  A part
     that is another is Unexpected and is left as it was.  A sensor that failed is
     started again. *)
  val start : sensor -> (started, error) result

  (* How the sensor is pulled along each of its axes, in thousandths of g, from ~2000 to
     2000.  A chip that lies flat reads about 0, 0 and 1000.  The one of a micro:bit is on
     its back: there z is about ~1000 with the LEDs up, x 1000 with the right edge straight
     down, and y ~1000 with the bottom edge down.  A sensor that lost its power since it was
     started is Unexpected. *)
  val read : started -> ({x : int, y : int, z : int}, error) result

  (* The same for a program with nothing else to do: it starts the sensor and reads it, at
     every call.  A sensor that fails is started again each second, without end, and the
     call says the first failure with Log.line. *)
  val acceleration : sensor -> {x : int, y : int, z : int}

  (* What to look at, as a line for a person. *)
  val explain : error -> string
end = struct
  type sensor = I2c.device
  datatype error = datatype Registers.error
  datatype started = Started of I2c.device

  val g = 1000

  val identity = 0wx0F : u8

  (* The 0x80 beside a register's number has the part go on to the next one with each byte. *)
  val settings = 0wxA0 : u8      (* from register 0x20 on, five of them *)
  val pulls = 0wxA8 : u8         (* from register 0x28 on, two bytes for each axis *)

  (* The first four settings: 400 measurements a second of all three axes; no filter, which
     would take the earth's pull away; no signal on the part's first pin; and a range of 2 g
     each way, by twelve bits at the top of sixteen, with the two bytes of a number from one
     measurement.  The fifth is 0, for no queue. *)
  val measuring = 0wx77000088 : u32

  (* Where this is not 0 a part at rest measures ten times a second, whatever its settings
     say. *)
  val restsBelow = 0wx3E : u8

  val countsInOneG = 16384       (* in that range *)

  (* A number of which only one byte was read stands still until the other is read too, and
     the reading of an earlier program may have been cut off there.  So all are read once,
     and what they say is dropped. *)
  fun release part = Registers.read (part, pulls, 6, fn _ => SOME ())

  (* With twelve bits the seventh measurement is the first that is right. *)
  fun settle () = Process.sleep (Time.fromMilliseconds 20)

  fun start part =
    let
      val* () = Registers.read (part, identity, 1, fn reply =>
        case reply of <<0x33:u8>> => SOME () | _ => NONE)
      val* () = Registers.write (part, restsBelow, 0w0)
      val* () = Registers.exchange
        (part, 0, fn room => Buffer.buildInto (room, <<settings:u8, measuring:u32be, 0:u8>>),
         fn _ => SOME ())
      val* () = release part
      val () = settle ()
    in
      Ok (Started part)
    end

  (* Counts as thousandths of g, to the nearest, a half away from 0. *)
  fun thousandths count =
    let val half = countsInOneG div 2
    in Int.quot (count * g + (if count < 0 then ~half else half), countsInOneG) end

  (* The settings, three registers that say nothing here, and the pulls.  Settings that are
     not those of the start are what a loss of power leaves. *)
  fun read (Started part) =
    Registers.read (part, settings, 14, fn reply =>
      case reply of
        <<^measuring:u32be, 0:u8, _:u24be, x:i16le, y:i16le, z:i16le>> =>
          let fun axis count = thousandths (I16.toInt count)
          in SOME {x = axis x, y = axis y, z = axis z} end
      | _ => NONE)

  fun explain NoAnswer =
        "no LSM303AGR answers: look at its address; a micro:bit may have another motion sensor"
    | explain Bus = "the wires of the LSM303AGR fail: one is loose or touches another"
    | explain Unexpected =
        "the part that answers is no LSM303AGR, or loses its power: look at its name and its wires"

  fun acceleration sensor =
    Registers.wait
      (sensor, fn sensor => let val* started = start sensor in read started end, explain)
end
