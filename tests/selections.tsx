import { read, readPrimary, write, writeHtml, writePrimary } from "../api.c";

let stage = 0;
export default (
  <window title="Selection owner" w={240} h={80}>
    <div
      onFrame={() => {
        if (!stage) {
          const plain = "λ".repeat(40000);
          if (!writePrimary("first") || !writeHtml(plain, "<pre>" + plain + "</pre>")) {
            throw new Error("Cannot publish selections");
          }
          if (read() !== plain || readPrimary() !== "first") {
            throw new Error("Local selections interfered");
          }
          stage = 1;
        } else if (stage === 1 && readPrimary() === "external") {
          if (!write("plain")) {
            throw new Error("Plain copy failed");
          }
          stage = 2;
        }
        return false;
      }}
    >
      Selection transfer
    </div>
  </window>
);
