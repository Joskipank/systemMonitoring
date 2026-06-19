/* SysMon — клиентская логика веб-интерфейса.
   Опрашивает REST-API сервера, рисует живой график на <canvas>
   (без сторонних библиотек), обновляет показания, журнал и отчёт. */

(function () {
    "use strict";

    const POLL_MS = 1000;     // частота опроса /api/metrics
    const MAX_POINTS = 120;   // сколько точек держим в графике
    const COLORS = {
        cpu:  cssVar("--cpu"),
        mem:  cssVar("--mem"),
        disk: cssVar("--disk"),
        grid: "rgba(125,136,150,0.14)",
        text: cssVar("--muted")
    };

    const series = { cpu: [], mem: [], disk: [], t: [] };
    let logPaused = false;
    let connected = false;

    function cssVar(name) {
        return getComputedStyle(document.documentElement).getPropertyValue(name).trim();
    }

    function $(id) { return document.getElementById(id); }

    function fmtBytes(b) {
        if (!b && b !== 0) return "—";
        const u = ["Б", "КБ", "МБ", "ГБ", "ТБ", "ПБ"];
        let v = b, i = 0;
        while (v >= 1024 && i < u.length - 1) { v /= 1024; i++; }
        return v.toFixed(v >= 100 || i === 0 ? 0 : 1) + " " + u[i];
    }

    function loadColor(p) {
        if (p >= 90) return cssVar("--err");
        if (p >= 70) return cssVar("--warn");
        return cssVar("--ok");
    }

    /* -------- Вкладки -------- */
    document.querySelectorAll("nav.tabs button").forEach(function (b) {
        b.addEventListener("click", function () {
            document.querySelectorAll("nav.tabs button").forEach(x => x.classList.remove("active"));
            document.querySelectorAll(".tab").forEach(x => x.classList.remove("active"));
            b.classList.add("active");
            $(b.dataset.tab).classList.add("active");
            if (b.dataset.tab === "rep") loadReport();
            if (b.dataset.tab === "log") loadLogs();
        });
    });

    /* -------- Состояние соединения -------- */
    function setConn(ok) {
        connected = ok;
        $("pulse").classList.toggle("off", !ok);
        $("connState").textContent = ok ? "в сети" : "нет связи";
    }

    /* -------- Опрос метрик -------- */
    async function poll() {
        try {
            const r = await fetch("/api/metrics", { cache: "no-store" });
            if (!r.ok) throw new Error(r.status);
            const m = await r.json();
            setConn(true);
            applyMetric(m);
        } catch (e) {
            setConn(false);
        }
    }

    function pushPoint(arr, v) {
        arr.push(v);
        if (arr.length > MAX_POINTS) arr.shift();
    }

    function applyMetric(m) {
        // показания
        $("platform").textContent = "платформа: " + (m.cores ? (navigatorPlatformHint()) : "—");
        $("cpuVal").textContent = m.cpu.toFixed(1);
        $("memVal").textContent = m.mem.toFixed(1);
        $("diskVal").textContent = m.disk.toFixed(1);

        $("cpuSub").textContent = "ядер: " + m.cores;
        $("memSub").textContent = fmtBytes(m.memUsed) + " / " + fmtBytes(m.memTotal);
        $("diskSub").textContent = fmtBytes(m.diskUsed) + " / " + fmtBytes(m.diskTotal);

        setBar("cpuBar", m.cpu);
        setBar("memBar", m.mem);
        setBar("diskBar", m.disk);

        // часы из времени снимка
        if (m.time) $("clock").textContent = m.time.substring(11, 19) + " UTC";

        // график
        pushPoint(series.cpu, m.cpu);
        pushPoint(series.mem, m.mem);
        pushPoint(series.disk, m.disk);
        pushPoint(series.t, m.time ? m.time.substring(11, 19) : "");
        drawChart();

        // ядра
        renderCores(m.perCore || []);
    }

    function navigatorPlatformHint() {
        const p = (navigator.platform || "").toLowerCase();
        if (p.indexOf("win") >= 0) return "windows";
        if (p.indexOf("linux") >= 0) return "linux";
        if (p.indexOf("mac") >= 0) return "macos";
        return "хост";
    }

    function setBar(id, p) {
        const el = $(id);
        el.style.width = Math.max(0, Math.min(100, p)) + "%";
        el.style.background = loadColor(p);
    }

    function renderCores(cores) {
        const box = $("cores");
        if (!cores.length) { return; }
        let html = "";
        cores.forEach(function (v, i) {
            html += '<div class="core"><div class="n">CPU' + i + '</div>' +
                    '<div class="v">' + v.toFixed(0) + '%</div>' +
                    '<div class="bar"><span style="width:' + Math.min(100, v) +
                    '%;background:' + loadColor(v) + '"></span></div></div>';
        });
        box.innerHTML = html;
    }

    /* -------- График на canvas (без библиотек) -------- */
    const canvas = $("chart");
    const ctx = canvas.getContext("2d");

    function fitCanvas() {
        const ratio = window.devicePixelRatio || 1;
        const w = canvas.clientWidth, h = canvas.clientHeight;
        canvas.width = w * ratio;
        canvas.height = h * ratio;
        ctx.setTransform(ratio, 0, 0, ratio, 0, 0);
    }

    function drawChart() {
        const w = canvas.clientWidth, h = canvas.clientHeight;
        if (!w || !h) return;
        ctx.clearRect(0, 0, w, h);

        const padL = 34, padR = 8, padT = 10, padB = 18;
        const plotW = w - padL - padR, plotH = h - padT - padB;

        // сетка + подписи 0..100
        ctx.strokeStyle = COLORS.grid;
        ctx.fillStyle = COLORS.text;
        ctx.font = "11px ui-monospace, monospace";
        ctx.lineWidth = 1;
        ctx.textBaseline = "middle";
        for (let p = 0; p <= 100; p += 25) {
            const y = padT + plotH * (1 - p / 100);
            ctx.beginPath();
            ctx.moveTo(padL, y + 0.5);
            ctx.lineTo(w - padR, y + 0.5);
            ctx.stroke();
            ctx.fillText(String(p), 6, y);
        }

        const n = series.cpu.length;
        if (n < 2) return;
        const stepX = plotW / (MAX_POINTS - 1);
        const x0 = padL + (MAX_POINTS - n) * stepX;

        function trace(arr, color) {
            ctx.beginPath();
            for (let i = 0; i < arr.length; i++) {
                const x = x0 + i * stepX;
                const y = padT + plotH * (1 - Math.max(0, Math.min(100, arr[i])) / 100);
                if (i === 0) ctx.moveTo(x, y); else ctx.lineTo(x, y);
            }
            ctx.strokeStyle = color;
            ctx.lineWidth = 1.8;
            ctx.lineJoin = "round";
            ctx.stroke();

            // лёгкая заливка под линией
            ctx.lineTo(x0 + (arr.length - 1) * stepX, padT + plotH);
            ctx.lineTo(x0, padT + plotH);
            ctx.closePath();
            ctx.globalAlpha = 0.08;
            ctx.fillStyle = color;
            ctx.fill();
            ctx.globalAlpha = 1;
        }

        trace(series.disk, COLORS.disk);
        trace(series.mem, COLORS.mem);
        trace(series.cpu, COLORS.cpu);
    }

    /* -------- Журнал -------- */
    async function loadLogs() {
        if (logPaused) return;
        const n = $("logLimit").value;
        try {
            const r = await fetch("/api/logs?n=" + n, { cache: "no-store" });
            const data = await r.json();
            renderLogs(data.lines || []);
        } catch (e) { /* нет связи — оставляем как есть */ }
    }

    const RE = /^(\S+)\s+\[(\w+)\]\s+cpu=([\d.]+)\s+mem=([\d.]+)\s+disk=([\d.]+)\s+msg=(.*)$/;

    function renderLogs(lines) {
        const filter = $("logFilter").value;
        const body = $("logBody");
        let html = "";
        // новые сверху
        for (let i = lines.length - 1; i >= 0; i--) {
            const m = RE.exec(lines[i]);
            if (!m) continue;
            const lvl = m[2];
            if (filter && lvl !== filter) continue;
            html += "<tr><td>" + m[1] + "</td>" +
                    '<td><span class="lvl ' + lvl + '">' + lvl + "</span></td>" +
                    "<td>" + m[3] + "</td><td>" + m[4] + "</td><td>" + m[5] + "</td>" +
                    '<td class="msg">' + escapeHtml(m[6]) + "</td></tr>";
        }
        body.innerHTML = html || '<tr><td colspan="6" style="color:var(--dim);padding:18px">нет записей</td></tr>';
    }

    function escapeHtml(s) {
        return s.replace(/[&<>"]/g, c => ({ "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;" }[c]));
    }

    $("logLimit").addEventListener("change", loadLogs);
    $("logFilter").addEventListener("change", loadLogs);
    $("logPause").addEventListener("click", function () {
        logPaused = !logPaused;
        this.textContent = logPaused ? "▶ продолжить" : "⏸ пауза";
        if (!logPaused) loadLogs();
    });

    /* -------- Отчёт -------- */
    async function loadReport() {
        const pre = $("report");
        pre.textContent = "Загрузка отчёта…";
        try {
            const r = await fetch("/api/report.txt", { cache: "no-store" });
            pre.textContent = await r.text();
        } catch (e) {
            pre.textContent = "Не удалось загрузить отчёт — нет связи с сервером.";
        }
    }
    $("repRefresh").addEventListener("click", loadReport);

    /* -------- Старт -------- */
    window.addEventListener("resize", function () { fitCanvas(); drawChart(); });
    fitCanvas();

    // первичная история, чтобы график не был пустым
    (async function seed() {
        try {
            const r = await fetch("/api/history?n=" + MAX_POINTS, { cache: "no-store" });
            const arr = await r.json();
            arr.forEach(function (m) {
                pushPoint(series.cpu, m.cpu);
                pushPoint(series.mem, m.mem);
                pushPoint(series.disk, m.disk);
                pushPoint(series.t, m.time ? m.time.substring(11, 19) : "");
            });
            drawChart();
        } catch (e) { /* сервер ещё не накопил историю */ }
    })();

    poll();
    setInterval(poll, POLL_MS);
    setInterval(function () {
        if (document.querySelector('nav.tabs button[data-tab="log"]').classList.contains("active"))
            loadLogs();
    }, 2000);
})();
