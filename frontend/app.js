const canvas = document.getElementById("canvas");
const status = document.getElementById("status");

var Module = {
    canvas: canvas,

    preRun: [function () {
        Module.FS.mkdir("/saves");

        Module.FS.mount(
            Module.IDBFS,
            {},
            "/saves"
        );

        Module.addRunDependency("load_saves");

        Module.FS.syncfs(true, function (err) {
            if (err) {
                console.error("Save loading failed:", err);
                Module.abort("Could not load persistent saves");
                return;
            }

            console.log("Persistent saves loaded");

            Module.removeRunDependency("load_saves");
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

        status.textContent = "Emulator ready";
        canvas.focus();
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