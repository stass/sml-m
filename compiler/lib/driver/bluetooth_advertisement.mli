(** The packet that a board of one app advertises, laid out from the app's lines
    as spec/bluetooth lays it, with data of the greatest length.  A build asks only
    for its size, and there is one calculation of that, the packet: its bytes are
    whole here so that they can be held to those of the specification's cases. *)

(** What the data goes out under. *)
type key = Identifier of Bluetooth_identifier.t | Company of int

(** The key as an image states it. *)
val key_bytes : key -> string

(** [services] are those that the table has, [listed] those that the
    advertisement lists, and [data] is the key of the data and its greatest
    length. *)
type t = {
  services : Bluetooth_identifier.t list;
  listed : Bluetooth_identifier.t list;
  data : (key * int) option;
}

(** The fields of the packet in their order, each with what follows its length
    and its type; the bytes of the data are zeros. *)
val fields : t -> (Bluetooth.packet_field * string) list

(** The bytes of the packet that a field takes. *)
val field_bytes : Bluetooth.packet_field * string -> int
