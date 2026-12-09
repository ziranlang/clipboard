const done = '{"state":"done"}';
const pending = '{"state":"pending"}';
const error = '{"state":"error"}';

export function prepare() {
  let state = done;
  let timer: ReturnType<typeof setTimeout> | undefined;
  let sequence = 0;
  let currentRevision = 0;
  let disposed = false;

  async function clear(id: number, value: string) {
    try {
      const current = await navigator.clipboard.readText();
      if (current === value && id === currentRevision && !disposed) {
        await navigator.clipboard.writeText("");
      }
    } catch {
      // A background page or a page without clipboard-read permission cannot clear it.
    }
  }

  async function write(id: number, value: string, seconds: number) {
    try {
      await navigator.clipboard.writeText(value);
      if (id === sequence && !disposed) {
        state = done;
        currentRevision = id;
        if (timer !== undefined) {
          clearTimeout(timer);
        }
        timer = undefined;
        if (value.length !== 0 && seconds > 0) {
          timer = setTimeout(() => {
            void clear(id, value);
          }, seconds * 1000);
        }
      }
    } catch {
      if (id === sequence && !disposed) {
        state = error;
      }
    }
  }

  return {
    call(text: string): string {
      if (
        disposed ||
        typeof text !== "string" ||
        text.length > 25000 ||
        !navigator.clipboard
      ) {
        return error;
      }
      let request: { command?: unknown; value?: unknown; seconds?: unknown };
      try {
        request = JSON.parse(text);
      } catch {
        return error;
      }
      if (!request || typeof request !== "object") {
        return error;
      }
      if (request.command === "tick") {
        return done;
      }
      if (request.command === "status") {
        return state;
      }
      if (
        state === pending ||
        request.command !== "write" ||
        typeof request.value !== "string" ||
        request.value.includes("\0") ||
        new TextEncoder().encode(request.value).length >= 4096 ||
        typeof request.seconds !== "number" ||
        !Number.isInteger(request.seconds) ||
        request.seconds < 0 ||
        request.seconds > 3600
      ) {
        return error;
      }
      state = pending;
      void write(++sequence, request.value, request.seconds);
      return pending;
    },
    dispose() {
      disposed = true;
      if (timer !== undefined) {
        clearTimeout(timer);
      }
    }
  };
}
