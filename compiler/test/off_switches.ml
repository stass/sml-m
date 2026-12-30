let emit_every = { Driver.chosen with merging = Emit_every }

let alone : (string * Driver.options) list =
  [
    ("with every switch a chain", { Driver.chosen with search = Compare_chain });
    ("with the blocks in SSA order", { Driver.chosen with order = Ssa_order });
    ("with each loop's test above it", { Driver.chosen with order = Chained });
    ("with every jump to a jump kept", { Driver.chosen with jumps = Jump_as_written });
    ("with every function emitted", emit_every);
    ("with a step for every field", { Driver.chosen with fields = Fields_apart });
    ("with a field loaded, added to and stored apart",
      { Driver.chosen with field_sums = Add_apart });
    ("with a step for every move", { Driver.chosen with move_pairs = Moves_apart });
    ("with a step for a sum and one for its test", { Driver.chosen with counts = Count_apart });
    ("with the arity of every function kept", { Driver.chosen with arity = Keep_arity });
    ("with the calls through a value kept", { Driver.chosen with value_calls = Known_names });
    ("with every switch kept unfolded", { Driver.chosen with switches = Keep_switches });
    ("with every move of slot assignment kept", { Driver.chosen with coalescing = Keep_moves });
    ("with no bit test shared", { Driver.chosen with bit_tests = Each_rule });
    ("with every object of constants built", { Driver.chosen with constructions = Build_each });
    ("with all work where the program does it", { Driver.chosen with sinking = Keep_places });
    ("with no work moved but loads", { Driver.chosen with sinking = Sink_loads });
    ("with every value computed where it is used", { Driver.chosen with repeats = Compute_again });
    ("with what refs hold read after each join", { Driver.chosen with forwarding = Read_after_joins });
    ("with refs told apart by type alone", { Driver.chosen with objects = By_type_alone });
    ("with every length read where it is written", { Driver.chosen with lengths = Read_each_time });
    ("with every ref an object", { Driver.chosen with refs = Keep_refs; flat_refs = Keep_objects });
    ("with no flat ref", { Driver.chosen with flat_refs = Keep_objects });
    ("with no loop turned", { Driver.chosen with loop_tests = Keep_tests });
    ("with every constant loaded where it is read", { Driver.chosen with loop_constants = Load_at_uses });
    ("with no range of an integer used", { Driver.chosen with ranges = Ignore_ranges });
    ("with every constant of an index added apart", { Driver.chosen with addresses = Constants_apart });
    ("with no range of a loop's counter", { Driver.chosen with ranges = Ranges_without_counters });
    ("with every first test in the callee", { Driver.chosen with first_tests = Test_in_callee });
  ]

let also_alone : (string * Driver.options) list =
  [
    ("with no function as code", { Driver.chosen with closures = Keep_closures });
    ("with every call kept", { Driver.chosen with calls = Keep_calls });
    ("with every comparison apart from its branch", { Driver.chosen with branches = Compare_then_branch });
    ("with every constant of an addition loaded", { Driver.chosen with additions = Load_constant });
    ("with every operand of an element copied", { Driver.chosen with elements = Copy_operands });
  ]

let together =
  ( "with every off switch",
    {
      Driver.search = Compare_chain;
      order = Ssa_order;
      jumps = Jump_as_written;
      merging = Emit_every;
      fields = Fields_apart;
      field_sums = Add_apart;
      move_pairs = Moves_apart;
      counts = Count_apart;
      arity = Keep_arity;
      value_calls = Known_names;
      refs = Keep_refs;
      flat_refs = Keep_objects;
      switches = Keep_switches;
      lengths = Read_each_time;
      ranges = Ignore_ranges;
      addresses = Constants_apart;
      objects = By_type_alone;
      repeats = Compute_again;
      forwarding = Read_after_joins;
      loop_tests = Keep_tests;
      loop_constants = Load_at_uses;
      constructions = Build_each;
      sinking = Keep_places;
      coalescing = Keep_moves;
      bit_tests = Each_rule;
      closures = Keep_closures;
      branches = Compare_then_branch;
      additions = Load_constant;
      elements = Copy_operands;
      calls = Keep_calls;
      first_tests = Test_in_callee;
    } )
