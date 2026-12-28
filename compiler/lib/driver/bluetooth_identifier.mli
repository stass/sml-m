(** The identifiers by which Bluetooth tells services and characteristics apart:
    how a line of a project file states one, how one is derived from names, and
    which ones a place may not have (spec/bluetooth).

    A short identifier and its long form are one value here. *)

(** An identifier's 16 bytes, in the order in which it is written: what an image
    states. *)
type t = private string

(** [digits_of bytes] is any string of bytes as text, two hexadecimal digits of
    lower case for each. *)
val digits_of : string -> string

(** [read text] is the identifier that [text] writes: one of Bluetooth's own, as
    four hexadecimal digits, or any, as 36 characters.  [None] for a text of
    neither form. *)
val read : string -> t option

(** The identifier of a service, or of a line of data, that states none. *)
val of_service : string -> t

(** [of_characteristic ~service name] is that of the characteristic [name] of the
    service called [service]. *)
val of_characteristic : service:string -> string -> t

(** Whether [name] holds the text that stands between the names of a service and of
    a characteristic where an identifier is derived.  No service has such a
    name, or two pairs of names could have one identifier. *)
val holds_separator : string -> bool

(** [short identifier] is its number among Bluetooth's short ones, if it is one. *)
val short : t -> int option

(** What a row of the table, or a field of data, goes out under. *)
type place = Service | Characteristic

(** Whether the firmware keeps the identifier from that place of an image.  Data
    is held to what a service is. *)
val is_kept : t -> place -> bool

(** The bytes that are sent: two for a short one and 16 else, the low one first. *)
val on_air : t -> string

(** The identifier as a line states it, the shorter way where there are two. *)
val written : t -> string
