/// <reference types="react" />

interface ImportMetaEnv {
  readonly DEV: boolean;
  readonly PROD: boolean;
  readonly MODE: string;
  readonly VITE_GILI_FREE_URL?: string;
  readonly [key: string]: string | boolean | undefined;
}

interface ImportMeta {
  readonly env: ImportMetaEnv;
}

interface ReadableStream {
  pipeThrough<T>(
    transform: { readable: ReadableStream<T>; writable: WritableStream<BufferSource> },
    options?: StreamPipeOptions,
  ): ReadableStream<T>;
}

declare module "react-dom-original" {
  export * from "react-dom";
}
