(** Page_compiler: smlmc's answers for a page.  The program gives JavaScript a
    function, [smlmc(words, read)], and a value, [smlmcTooDeep], and does no more.

    [words] are the arguments that follow smlmc's name, and [read] takes a path
    and gives the bytes there, a [Uint8Array], or [null].  The answer has
    [status], [stdout] and [stderr] as smlmc's, and [files], each with its
    [role], [path] and [contents], which smlmc would write.  Nothing is judged by the
    verifier here: the page has it, and keeps no file of an image that it
    refuses.

    [smlmcTooDeep] is the answer to a program that takes more than the stack.  The
    engine ends the call then with an error of its own, which no OCaml code of the
    module sees, so the caller gives the answer. *)
