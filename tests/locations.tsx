import { exit } from "../../process/process";
import { env } from "../../process/command";
import { readFiles, readLocations, writeFiles, writeLocations } from "../api.c";

function check() {
  const uri = "dav://files/Team%20files/report.txt";
  if (writeFiles([uri], "copy").ok) throw "Local file API accepted a server";
  const result = writeLocations([uri], "cut");
  if (env("ZX_NAMESPACE_ROOT") !== "/") {
    if (result.ok) throw "Rooted window accepted a server";
    return 0;
  }
  if (!result.ok) throw result.message;
  const received = readLocations();
  if (
    !received.ok ||
    received.action !== "cut" ||
    received.paths.length !== 1 ||
    received.paths[0] !== uri
  )
    throw JSON.stringify(received);
  if (readFiles().ok) throw "Remote clipboard leaked through local API";
  for (const bad of [
    "dav://user:pass@files/x",
    "dav://files/x\nfile:///tmp",
    "https://files/x",
    "sftp://files/"
  ]) {
    if (writeLocations([uri, bad], "copy").ok) throw "Invalid reference allowed";
  }
  const unchanged = readLocations();
  if (!unchanged.ok || unchanged.action !== "cut")
    throw "Invalid offer replaced selection";
  console.log("Remote selection passed");
  return 0;
}
export default (
  <window title="Clipboard test" w={250} h={100}>
    <div
      onFrame={() => {
        exit(check());
        return false;
      }}
    >
      Clipboard test
    </div>
  </window>
);
