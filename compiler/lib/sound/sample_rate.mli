(** The one rate of a converted sound, and the conversion of samples to it.

    A result is the weighted mean of the samples about its instant, and what
    lies before the first and after the last is silence.  The weights are a low
    pass at the lower of the two rates, so a pitch that the result cannot hold is
    taken away and does not come back as another. *)

(** The samples of a second of a converted sound. *)
val per_second : int

(** The least and the most samples of a second that are converted. *)
val least : int

val most : int

(** [length ~rate count] is the length of what {!converted} makes of [count]
    samples, those that the last instant of the sound needs included.  [rate] is
    from [least] to [most], and [count] below 2^32. *)
val length : rate:int -> int -> int

(** [converted ~rate samples] is [samples], of which [rate] are a second, as
    [per_second] a second: themselves where the rates are one.  Each lies within
    2^31 of zero, and a result can lie a little beyond the greatest of them.
    [rate] is from [least] to [most]. *)
val converted : rate:int -> int64 iarray -> int64 iarray
