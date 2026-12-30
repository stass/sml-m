(** A project with sound files, given as a list of files, and a library [sound] of
    its own to build it with. *)

(** A library with the structure that a program's sounds need, which plays nothing:
    [Sound.length sound] is the bytes of a sound and [Sound.byte (sound, i)] one of them
    as an [int]; [Sound.rest n] is a sound of no file. *)
val library : Libraries.shipped

(** The libraries of a program that names this one alone. *)
val libraries : Libraries.t

(** A project file that names the library, with [lines] under [[sounds]]. *)
val project_file : string -> string

(** What a build is given of the project of [manifest] and [files], in which a path is
    beside the project file, or why the project is refused. *)
val read :
  ?shipped:Libraries.shipped list ->
  files:(string * string) list ->
  Manifest.t ->
  (Libraries.t * Sound_table.sound list, string) result

(** A file whose [count] samples run through every byte of the law that a level of 16
    bits becomes, over and over, from the [first] step of that way on. *)
val every_level : ?first:int -> int -> string
