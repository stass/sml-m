(** The container of an image:
    the one writer of the header and the directory, around the sections
    Code_sections and Shape_section write.  The layouts, the values of a version 1 header,
    the section kinds and the alignment are facts of spec/image, read
    through the generated Image module.  The runtime's container reader
    (runtime/src/container.h) is the independent decoder of what this
    writes. *)

(** What an image asks for a need that policy leaves open: the board's name of a
    device, 1 to 31 printable characters without a space; the value of each
    parameter of its kind, in the order of their names; and an end policy, one
    more than its place in the order of the names of its kind's.  A parameter is a
    number, or a string of any bytes, [Image.greatest_string_bytes] at most. *)
type value = Number of int64 | Text of string

type request = { device : string; values : value list; end_policy : int }

(** A device that a process is handed: the identification of its kind, the
    name of the field that has it, and the request that it carries, if any.  Or a
    setting of the app, a device that is configured and that no process is handed,
    whose name is the one that policy binds it by. *)
type need = { kind : string; name : string; request : request option }

(** A class's mailbox: the number of its message descriptor, and the registration
    slots of each process, whose markers the ring has room for beside its
    messages. *)
type mailbox = { descriptor : int; registrations : int }

(** What follows an end of a class's processes, for a class that restarts:
    after a fault and after a return, at most [limit] restarts of a process
    slot in [window_ms] milliseconds of its time alive. *)
type restart = {
  on_fault : Image.fault_policy;
  on_exit : Image.exit_policy;
  limit : int;
  window_ms : int64;
}

(** The range of the heap of every process whose class shares the app's: the
    most bytes it has, which it gets wherever they fit, and the least. *)
type shared_heap = { share : int64; least : int64 }

(** A process class as an image states it: the function ID of its entry, and
    the processes that start with the app, its slots, the memory its blocks lie
    in, and the bytes of the stack, the heap space and the scratch of each
    process. *)
type process_class = {
  entry : int;
  start : int;
  slots : int;
  memory : Image.process_memory;
  stack_bytes : int64;
  heap_space_bytes : int64 option;  (** [None] for a class whose heap is the app's shared one *)
  scratch_bytes : int64;
  mailbox : mailbox option;
  argument : int option;
      (** the number of the descriptor of what a spawn hands a process, [None] for
          a class that starts with the app *)
  mailbox_bytes : int64;
      (** of the ring, in which the messages and the argument arrive: 0 for a
          class with neither *)
  restart : restart option;  (** [None] for a class whose processes stay ended *)
  needs : need list;  (** the devices its process is handed, in their order *)
}

(** [write ?debug sections shapes ~schemas ~constants ~message_limit ~shared_heap ~text_ring_bytes
    ~settings ~classes] is the image holding them: the header of version 1, one directory record for each
    present kind in the order of their IDs, and the sections in that order,
    each at the first aligned offset after the one before it, with zero
    padding; the CRC-32 of the whole image with its CRC field zero.  The code
    section, the function table and the root-map table are [sections], the shape
    section [shapes], the schema section [schemas], the constant section
    [constants], and the quota section [message_limit], the most bytes a
    message of the app encodes to, [shared_heap], then the table of [classes],
    [text_ring_bytes], the ring of the queue in which what the program says waits, and
    [settings], of each of which an image without one says nothing; the optional
    debug section is [debug] (Debug_section.write), or is left out.  The header
    counts [classes].

    The bytes depend on the arguments alone, so two builds of one program
    write one image.  Every value fits its field, since [sections] is
    within the bounds of Code_sections.write, a class that states a heap states
    one of some bytes, and [shared_heap] is there exactly where a class shares;
    [Invalid_argument] would be a bug here. *)
val write : ?debug:string -> Code_sections.t -> Shape_section.t ->
  schemas:Schema_section.t -> constants:string ->
  message_limit:int -> shared_heap:shared_heap option ->
  text_ring_bytes:int option -> settings:need list -> classes:process_class list -> string

(** [crc32 bytes] is the IEEE reflected CRC-32 of [bytes], the checksum of
    the header's CRC field. *)
val crc32 : string -> int32
