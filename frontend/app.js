const canvas = document.getElementById("canvas");
const status = document.getElementById("status");

var Module = {
    canvas: canvas,

    preRun: [function () {

        // Persistent cartridge saves
        Module.FS.mkdir("/saves");

        Module.FS.mount(
            Module.IDBFS, {}, "/saves"
        );

        // Persistent ROM library
        Module.FS.mkdir("/roms");

        Module.FS.mount(
            Module.IDBFS, {}, "/roms"
        );

        // Retrieve all persistent files
        Module.addRunDependency("load_storage");

        Module.FS.syncfs(true, function (err) {

            if (err) {
                console.error("Storage loading failed:", err);
            } else {
                console.log("Persistent storage loaded");
            }

            Module.removeRunDependency("load_storage");
        });
    }],
    print: function (...args) {
        console.log(...args);
    },

    printErr: function (...args) {
        console.error(...args);
    },

    setStatus: function (text) {
        status.textContent = text || "Emulator ready";
    },

    onRuntimeInitialized: function () {

        emulatorReady = true;

        romInput.disabled = false;

        refreshRomLibrary();

        status.textContent = "Select a game";
    },

    onAbort: function (reason) {
        status.textContent = "Emulator error";
        console.error(reason);
    }
};

document.getElementById("fullscreen")
    .addEventListener("click", async () => {
        if (!document.fullscreenElement) {
            await canvas.requestFullscreen();
        } else {
            await document.exitFullscreen();
        }

        canvas.focus();
    });

canvas.addEventListener("click", () => {
    canvas.focus();
});

const gameKeys = [
    "ArrowUp",
    "ArrowDown",
    "ArrowLeft",
    "ArrowRight",
    "Backspace",
    "Enter",
    "z",
    "x"
];
let emulatorReady = false;

const activePointers = new Map();

function setButton(button, pressed) {
    if (!emulatorReady)
        return;

    Module._set_button(button, pressed ? 1 : 0);
}

document.querySelectorAll("[data-button]")
    .forEach(element => {

        const button = Number(element.dataset.button);

        element.addEventListener("pointerdown", event => {
            event.preventDefault();

            if (!emulatorReady)
                return;

            element.setPointerCapture(event.pointerId);

            activePointers.set(event.pointerId, button);

            element.classList.add("pressed");

            setButton(button, true);
        });

        function release(event) {
            if (!activePointers.has(event.pointerId))
                return;

            activePointers.delete(event.pointerId);

            const stillPressed =
                [...activePointers.values()].includes(button);

            if (!stillPressed) {
                element.classList.remove("pressed");
                setButton(button, false);
            }
        }

        element.addEventListener("pointerup", release);
        element.addEventListener("pointercancel", release);
        element.addEventListener("lostpointercapture", release);
    });

canvas.addEventListener("keydown", (event) => {
    if (gameKeys.includes(event.key)) {
        event.preventDefault();
    }
});
function releaseAllButtons() {
    activePointers.clear();

    for (let i = 0; i < 8; i++) {
        setButton(i, false);
    }

    document.querySelectorAll(".pressed")
        .forEach(element => {
            element.classList.remove("pressed");
        });
}

window.addEventListener("blur", releaseAllButtons);

document.addEventListener("visibilitychange", () => {
    if (document.hidden)
        releaseAllButtons();
});
function syncStorage() {
    return new Promise((resolve, reject) => {
        Module.FS.syncfs(false, error => {
            if (error)
                reject(error);
            else
                resolve();
        });
    });
}
const romInput = document.getElementById("rom-input");
const romList = document.getElementById("rom-list");

romInput.addEventListener("change", async (event) => {

    if (!emulatorReady)
        return;

    const files = Array.from(event.target.files);

    romInput.disabled = true;

    try {
        for (const file of files) {

            const data = new Uint8Array(
                await file.arrayBuffer()
            );

            if (data.length < 0x150) {
                console.error("Invalid ROM:", file.name);
                continue;
            }

            const filename = file.name.replace(
                /[^a-zA-Z0-9._-]/g, "_"
            );

            const path = "/roms/" + filename;

            Module.FS.writeFile(path, data);

            console.log("Imported:", filename);
        }

        // Persist all newly imported ROMs.
        await syncStorage();

        refreshRomLibrary();

        status.textContent = "ROM library updated";

    } catch (error) {

        console.error(error);
        status.textContent = "Failed to store ROMs";

    } finally {

        romInput.disabled = false;
        romInput.value = "";
    }
});
function getStoredRoms() {

    return Module.FS.readdir("/roms")
        .filter(name => name.toLowerCase().endsWith(".gb"))
        .sort();
}
function refreshRomLibrary() {

    romList.replaceChildren();

    const files = getStoredRoms();

    if (files.length === 0) {

        romList.textContent = "No ROMs imported";

        return;
    }

    for (const filename of files) {

        const path = "/roms/" + filename;

        const stats = Module.FS.stat(path);

        const row = document.createElement("div");
        row.className = "rom-entry";

        const info = document.createElement("div");

        const title = document.createElement("strong");

        title.textContent = filename
            .replace(/\.gb$/i, "")
            .replaceAll("_", " ");

        const size = document.createElement("small");

        size.textContent =
            (stats.size / 1024).toFixed(0) + " KiB";

        info.append(title, size);

        const play = document.createElement("button");
        play.textContent = "Play";

        play.addEventListener("click", () => {
            launchRom(filename);
        });

        const remove = document.createElement("button");
        remove.textContent = "Delete";

        remove.addEventListener("click", async () => {
            await deleteRom(filename);
        });

        row.append(info, play, remove);

        romList.appendChild(row);
    }
}
let currentRom = null;

function launchRom(filename) {

    if (!emulatorReady)
        return;

    if (currentRom !== null) {
        status.textContent =
            "Refresh the page to switch games";
        return;
    }

    const path = "/roms/" + filename;

    const success = Module.ccall(
        "web_load_rom",
        "number",
        ["string"],
        [path]
    );

    if (!success) {
        status.textContent = "Failed to launch ROM";
        return;
    }

    currentRom = filename;

    // Hide the game library.
    document.getElementById("rom-library").hidden = true;
    document.getElementById("back-to-library").hidden = false;

    status.textContent = "Playing " + filename;

    canvas.focus();
}
async function deleteRom(filename) {

    if (filename === currentRom) {
        status.textContent =
            "Stop the game before deleting it";
        return;
    }

    if (!confirm("Delete " + filename + "?"))
        return;

    try {

        Module.FS.unlink("/roms/" + filename);

        await syncStorage();

        refreshRomLibrary();

        status.textContent = "ROM deleted";

    } catch (error) {

        console.error(error);

        status.textContent = "Deletion failed";
    }
}
document.getElementById("back-to-library")
    .addEventListener("click", async () => {

        try {
            await syncStorage();
            window.location.reload();
        } catch (error) {
            console.error(error);
            status.textContent = "Storage synchronization failed";
        }
    });


const mobileControls = document.querySelector(".mobile-controls");

mobileControls.addEventListener("contextmenu", event => {
    event.preventDefault();
});

mobileControls.addEventListener("selectstart", event => {
    event.preventDefault();
});

mobileControls.addEventListener("dragstart", event => {
    event.preventDefault();
});
if (!document.fullscreenEnabled) {
    document.getElementById("fullscreen").hidden = true;
}
const turboButton = document.getElementById("turbo");

const TURBO_SPEED = 8.0;

turboButton.addEventListener("pointerdown", event => {
    event.preventDefault();

    if (!emulatorReady)
        return;

    turboButton.setPointerCapture(event.pointerId);

    Module._set_speed(TURBO_SPEED);

    turboButton.classList.add("pressed");
});

function releaseTurbo() {
    if (!emulatorReady)
        return;

    Module._set_speed(1.0);

    turboButton.classList.remove("pressed");
}

turboButton.addEventListener("pointerup", releaseTurbo);
turboButton.addEventListener("pointercancel", releaseTurbo);
turboButton.addEventListener("lostpointercapture", releaseTurbo);

window.addEventListener("blur", releaseTurbo);

document.addEventListener("visibilitychange", () => {
    if (document.hidden)
        releaseTurbo();
});