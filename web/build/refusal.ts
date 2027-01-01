// refusal: why the site is not written, in one line for whoever changed its sources.

export class Refusal extends Error {}
export const refuse = (why: string): never => { throw new Refusal(why); };
