declare module 'juce-bridge' {
  export function getNativeFunction(name: string): (...args: unknown[]) => Promise<unknown>;
}
