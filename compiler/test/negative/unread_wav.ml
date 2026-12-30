(* expect-error: Type string is not a subtype of Wav.t *)
(* A file whose samples are read is one whose head and sizes were judged: Wav.read
   is the only way to one. *)

let unread (bytes : string) = (bytes :> Wav.t)
