// programs: the programs that the visitor asks for, each fetched once.  The last one
// asked for is the one that comes, however the files of others arrive.

export type Programs<Program> = {
  // Calls came with the program, at once where it is here, or lost where it does not
  // come; and neither, once another is asked for or this one is called off.
  ask(name: string, came: (program: Program) => void, lost: () => void): void;
  callOff(): void;
};

export function madePrograms<Program>(fetched: (name: string) => Promise<Program>): Programs<Program> {
  const here = new Map<string, Program>();
  // The number of the last question.
  let asked = 0;

  return {
    ask(name, came, lost) {
      const mine = ++asked;
      const program = here.get(name);
      if (program !== undefined) return came(program);
      fetched(name).then((program) => {
        here.set(name, program);
        if (mine === asked) came(program);
      }, () => {
        if (mine === asked) lost();
      });
    },
    callOff() {
      asked++;
    },
  };
}
