<script>
	import { onMount, onDestroy } from "svelte";

	const API_URL = "http://127.0.0.1:5000";

	// --- Estado de la App ---
	let username = "admin";
	let password = "sopes2_202004071";
	let estaLogueado = false;
	let rol = "";
	let errorLogin = "";

	// --- Estado de Estadísticas ---
	let ramUsage = 0;
	let cpuUsage = 0;
	let timer;

	// --- Estado del Canvas ---
	let canvasElement;
	let ctx;
	let screenWidth = 0;
	let screenHeight = 0;

	// --- Estado del Pointer Lock ---
	let pointerLocked = false;
	let canvasContainer;

	// --- Estado del Panel de Control Manual ---
	let showManualControls = false;
	let manualMouseX = 0;
	let manualMouseY = 0;
	let testKeyInput = "";
	let lastSentCommand = "";

	// --- Mapeo de Eventos a Códigos de Syscall ---
	const LINUX_BTN_MAP = {
		0: 272, // BTN_LEFT
		1: 274, // BTN_MIDDLE
		2: 273, // BTN_RIGHT
	};

	const LINUX_KEY_MAP = {
		KeyA: 30,
		KeyB: 48,
		KeyC: 46,
		KeyD: 32,
		KeyE: 18,
		KeyF: 33,
		KeyG: 34,
		KeyH: 35,
		KeyI: 23,
		KeyJ: 36,
		KeyK: 37,
		KeyL: 38,
		KeyM: 50,
		KeyN: 49,
		KeyO: 24,
		KeyP: 25,
		KeyQ: 16,
		KeyR: 19,
		KeyS: 31,
		KeyT: 20,
		KeyU: 22,
		KeyV: 47,
		KeyW: 17,
		KeyX: 45,
		KeyY: 21,
		KeyZ: 44,
		Digit1: 2,
		Digit2: 3,
		Digit3: 4,
		Digit4: 5,
		Digit5: 6,
		Digit6: 7,
		Digit7: 8,
		Digit8: 9,
		Digit9: 10,
		Digit0: 11,
		Enter: 28,
		Escape: 1,
		Backspace: 14,
		Tab: 15,
		Space: 57,
		Minus: 12,
		Equal: 13,
		BracketLeft: 26,
		BracketRight: 27,
		Backslash: 43,
		Semicolon: 39,
		Quote: 40,
		Backquote: 41,
		Comma: 51,
		Period: 52,
		Slash: 53,
		ArrowUp: 103,
		ArrowDown: 108,
		ArrowLeft: 105,
		ArrowRight: 106,
		ShiftLeft: 42,
		ShiftRight: 54,
		ControlLeft: 29,
		ControlRight: 97,
		AltLeft: 56,
		AltRight: 100,
	};

	// --- Lógica de Login ---
	async function handleLogin() {
		errorLogin = "";
		try {
			const res = await fetch(`${API_URL}/login`, {
				method: "POST",
				headers: { "Content-Type": "application/json" },
				body: JSON.stringify({ username, password }),
			});
			const data = await res.json();
			if (res.ok) {
				estaLogueado = true;
				rol = data.role;
				iniciarMonitoreo();
			} else {
				errorLogin = data.error;
			}
		} catch (e) {
			errorLogin = "Error de conexión con el servidor API.";
		}
	}

	// --- Lógica de Logout ---
	async function handleLogout() {
		await fetch(`${API_URL}/logout`, { method: "POST" });
		estaLogueado = false;
		rol = "";
		clearInterval(timer);
		clearCanvas();
		exitPointerLock();
	}

	// --- Lógica de Monitoreo ---
	async function fetchStats() {
		try {
			const resRam = await fetch(`${API_URL}/stats/ram`);
			const dataRam = await resRam.json();
			ramUsage = dataRam.ram_percentage;
			const resCpu = await fetch(`${API_URL}/stats/cpu`);
			const dataCpu = await resCpu.json();
			cpuUsage = dataCpu.cpu_percentage;
		} catch (e) {
			console.error("Error pidiendo stats", e);
		}
	}

	// --- Lógica de Captura de Pantalla ---
	async function fetchScreen() {
		try {
			const res = await fetch(`${API_URL}/screen`);
			if (!res.ok) return;

			const width = parseInt(res.headers.get("X-Screen-Width"));
			const height = parseInt(res.headers.get("X-Screen-Height"));

			if (screenWidth !== width || screenHeight !== height) {
				screenWidth = width;
				screenHeight = height;
				canvasElement.width = width;
				canvasElement.height = height;
				ctx = canvasElement.getContext("2d");
			}

			const arrayBuffer = await res.arrayBuffer();
			const sourceView = new Uint8Array(arrayBuffer);
			const imageData = ctx.createImageData(width, height);
			const destView = imageData.data;

			for (let i = 0; i < width * height; i++) {
				const srcIdx = i * 4;
				const destIdx = i * 4;
				destView[destIdx + 0] = sourceView[srcIdx + 0]; // R
				destView[destIdx + 1] = sourceView[srcIdx + 1]; // G
				destView[destIdx + 2] = sourceView[srcIdx + 2]; // B
				destView[destIdx + 3] = 255; // A
			}
			ctx.putImageData(imageData, 0, 0);
		} catch (e) {
			console.error("Error dibujando la pantalla:", e);
		}
	}

	function clearCanvas() {
		if (ctx) {
			ctx.fillStyle = "#1a1a1a";
			ctx.fillRect(0, 0, screenWidth, screenHeight);
		}
	}

	function iniciarMonitoreo() {
		timer = setInterval(() => {
			fetchStats();
			if (estaLogueado) {
				fetchScreen();
			}
		}, 1000);

		fetchStats();
		fetchScreen();
	}

	// --- Lógica de Pointer Lock ---
	function requestPointerLock() {
		if (rol !== "control" || !canvasElement) return;

		console.log("Solicitando pointer lock...");
		canvasElement.requestPointerLock();
	}

	function exitPointerLock() {
		if (typeof document === "undefined") return;
		if (document.pointerLockElement === canvasElement) {
			document.exitPointerLock();
		}
	}

	function handlePointerLockChange() {
		if (typeof document === "undefined") return;
		const isLocked = document.pointerLockElement === canvasElement;
		console.log("Pointer lock cambió:", isLocked);
		pointerLocked = isLocked;
	}

	function handlePointerLockError() {
		console.error("Error al capturar el puntero");
		pointerLocked = false;
	}

	// --- Lógica de Control Remoto ---
	async function sendControlEvent(type, arg1, arg2) {
		if (rol !== "control") return;

		try {
			await fetch(`${API_URL}/control`, {
				method: "POST",
				headers: { "Content-Type": "application/json" },
				body: JSON.stringify({ type, arg1, arg2 }),
			});

			// Actualizar último comando enviado
			const typeNames = ["Mouse Move", "Mouse Button", "Keyboard"];
			lastSentCommand = `${typeNames[type]}: ${arg1}, ${arg2}`;
			setTimeout(() => (lastSentCommand = ""), 2000);
		} catch (e) {
			console.error("Error enviando control:", e);
		}
	}

	// --- Movimiento Natural del Mouse con Pointer Lock ---
	function handleMouseMove(event) {
		if (rol !== "control" || !pointerLocked) return;

		// Con pointer lock, movementX/Y ya son valores en píxeles del canvas
		const movementX = Math.round(event.movementX);
		const movementY = Math.round(event.movementY);

		if (movementX !== 0 || movementY !== 0) {
			sendControlEvent(0, movementX, movementY);
		}
	}

	function handleMouseClick(event) {
		event.preventDefault();

		const buttonCode = LINUX_BTN_MAP[event.button];
		if (buttonCode === undefined) return;

		const state = event.type === "mousedown" ? 1 : 0;
		sendControlEvent(1, buttonCode, state);
	}

	function handleKey(event) {
		// No prevenir si estamos en un input
		if (
			event.target.tagName === "INPUT" ||
			event.target.tagName === "TEXTAREA"
		) {
			return;
		}

		event.preventDefault();

		const keyCode = LINUX_KEY_MAP[event.code];
		if (keyCode === undefined) return;

		const state = event.type === "keydown" ? 1 : 0;
		sendControlEvent(2, keyCode, state);
	}

	function handleCanvasClick() {
		console.log(
			"Canvas clickeado, rol:",
			rol,
			"pointerLocked:",
			pointerLocked,
		);
		if (rol === "control" && !pointerLocked) {
			requestPointerLock();
		}
	}

	// --- Controles Manuales ---
	function sendManualMouseMove() {
		sendControlEvent(0, parseInt(manualMouseX), parseInt(manualMouseY));
		manualMouseX = 0;
		manualMouseY = 0;
	}

	function sendManualMouseButton(button, state) {
		const buttonCode = LINUX_BTN_MAP[button];
		sendControlEvent(1, buttonCode, state);
	}

	function sendManualKey(keyCode, state) {
		sendControlEvent(2, keyCode, state);
	}

	function testKey() {
		if (!testKeyInput) return;

		const keyCode = LINUX_KEY_MAP[testKeyInput];
		if (keyCode) {
			// Simular keydown y keyup
			sendControlEvent(2, keyCode, 1);
			setTimeout(() => sendControlEvent(2, keyCode, 0), 100);
		}
	}

	// Setup pointer lock listeners con onMount
	onMount(() => {
		if (typeof document !== "undefined") {
			document.addEventListener(
				"pointerlockchange",
				handlePointerLockChange,
			);
			document.addEventListener(
				"pointerlockerror",
				handlePointerLockError,
			);
		}
	});

	onDestroy(() => {
		if (timer) clearInterval(timer);
		exitPointerLock();

		// Limpiar event listeners
		if (typeof document !== "undefined") {
			document.removeEventListener(
				"pointerlockchange",
				handlePointerLockChange,
			);
			document.removeEventListener(
				"pointerlockerror",
				handlePointerLockError,
			);
		}
	});
</script>

<svelte:window
	on:keydown={(e) => rol === "control" && pointerLocked && handleKey(e)}
	on:keyup={(e) => rol === "control" && pointerLocked && handleKey(e)}
/>

<main>
	{#if !estaLogueado}
		<div class="login-container">
			<div class="login-card">
				<div class="login-header">
					<svg
						class="logo-icon"
						viewBox="0 0 24 24"
						fill="none"
						stroke="currentColor"
						stroke-width="2"
					>
						<rect x="2" y="3" width="20" height="14" rx="2" />
						<line x1="8" y1="21" x2="16" y2="21" />
						<line x1="12" y1="17" x2="12" y2="21" />
					</svg>
					<h1>USACLinux Remote</h1>
					<p class="subtitle">Escritorio Remoto Seguro</p>
				</div>

				<form on:submit|preventDefault={handleLogin}>
					<div class="input-group">
						<label for="username">Usuario</label>
						<input
							id="username"
							type="text"
							bind:value={username}
							placeholder="Ingresa tu usuario"
						/>
					</div>

					<div class="input-group">
						<label for="password">Contraseña</label>
						<input
							id="password"
							type="password"
							bind:value={password}
							placeholder="Ingresa tu contraseña"
						/>
					</div>

					<button type="submit" class="btn-primary">
						Iniciar Sesión
					</button>
				</form>

				{#if errorLogin}
					<div class="error-message">
						<svg
							viewBox="0 0 24 24"
							fill="none"
							stroke="currentColor"
							stroke-width="2"
						>
							<circle cx="12" cy="12" r="10" />
							<line x1="12" y1="8" x2="12" y2="12" />
							<line x1="12" y1="16" x2="12.01" y2="16" />
						</svg>
						{errorLogin}
					</div>
				{/if}
			</div>
		</div>
	{:else}
		<div class="dashboard">
			<header>
				<div class="header-left">
					<h2>Dashboard</h2>
					<span
						class="role-badge"
						class:control={rol === "control"}
						class:view={rol === "view"}
					>
						{rol === "control"
							? "🎮 Control Total"
							: "👁️ Solo Vista"}
					</span>
				</div>
				<div class="header-right">
					{#if rol === "control"}
						<button
							class="btn-secondary"
							on:click={() =>
								(showManualControls = !showManualControls)}
						>
							{showManualControls ? "Ocultar" : "Mostrar"} Controles
							Manuales
						</button>
					{/if}
					<button class="btn-danger" on:click={handleLogout}>
						Cerrar Sesión
					</button>
				</div>
			</header>

			<div class="stats-container">
				<div class="stat-card">
					<div class="stat-header">
						<h3>RAM</h3>
						<span class="stat-value">{ramUsage.toFixed(1)}%</span>
					</div>
					<div class="stat-bar">
						<div
							class="stat-fill ram"
							style="width: {ramUsage}%"
						></div>
					</div>
				</div>

				<div class="stat-card">
					<div class="stat-header">
						<h3>CPU</h3>
						<span class="stat-value">{cpuUsage.toFixed(1)}%</span>
					</div>
					<div class="stat-bar">
						<div
							class="stat-fill cpu"
							style="width: {cpuUsage}%"
						></div>
					</div>
				</div>
			</div>

			<div class="main-content">
				<div class="screen-section">
					<div class="screen-header">
						<h3>Pantalla Remota {screenWidth}x{screenHeight}</h3>
						{#if rol === "control"}
							<div class="control-status">
								{#if pointerLocked}
									<span class="status-active"
										>🟢 Control Activo</span
									>
									<button
										class="btn-small"
										on:click={exitPointerLock}
									>
										Liberar (ESC)
									</button>
								{:else}
									<span class="status-inactive"
										>🔴 Haz clic para controlar</span
									>
								{/if}
							</div>
						{/if}
					</div>

					<div class="screen-container" bind:this={canvasContainer}>
						<canvas
							bind:this={canvasElement}
							on:click={handleCanvasClick}
							on:mousemove={handleMouseMove}
							on:mousedown={handleMouseClick}
							on:mouseup={handleMouseClick}
							on:contextmenu|preventDefault
							class:locked={pointerLocked}
						>
							Tu navegador no soporta canvas.
						</canvas>

						{#if rol === "control" && !pointerLocked}
							<div
								class="canvas-overlay"
								on:click={handleCanvasClick}
							>
								<div class="overlay-message">
									<svg
										viewBox="0 0 24 24"
										fill="none"
										stroke="currentColor"
										stroke-width="2"
									>
										<path d="M9 11l3 3L22 4" />
										<path
											d="M21 12v7a2 2 0 01-2 2H5a2 2 0 01-2-2V5a2 2 0 012-2h11"
										/>
									</svg>
									<p>Haz clic aquí para tomar control</p>
									<small
										>El cursor se capturará para movimiento
										natural</small
									>
								</div>
							</div>
						{/if}
					</div>

					{#if lastSentCommand}
						<div class="command-feedback">
							✓ {lastSentCommand}
						</div>
					{/if}
				</div>

				{#if rol === "control" && showManualControls}
					<div class="manual-controls">
						<h3>⚙️ Controles Manuales</h3>

						<div class="control-section">
							<h4>Movimiento del Mouse</h4>
							<div class="control-grid">
								<div class="input-group-inline">
									<label>X:</label>
									<input
										type="number"
										bind:value={manualMouseX}
										placeholder="0"
									/>
								</div>
								<div class="input-group-inline">
									<label>Y:</label>
									<input
										type="number"
										bind:value={manualMouseY}
										placeholder="0"
									/>
								</div>
								<button
									class="btn-control"
									on:click={sendManualMouseMove}
								>
									Mover
								</button>
							</div>
						</div>

						<div class="control-section">
							<h4>Botones del Mouse</h4>
							<div class="button-grid">
								<button
									class="btn-control"
									on:mousedown={() =>
										sendManualMouseButton(0, 1)}
									on:mouseup={() =>
										sendManualMouseButton(0, 0)}
								>
									Clic Izquierdo
								</button>
								<button
									class="btn-control"
									on:mousedown={() =>
										sendManualMouseButton(2, 1)}
									on:mouseup={() =>
										sendManualMouseButton(2, 0)}
								>
									Clic Derecho
								</button>
								<button
									class="btn-control"
									on:mousedown={() =>
										sendManualMouseButton(1, 1)}
									on:mouseup={() =>
										sendManualMouseButton(1, 0)}
								>
									Clic Central
								</button>
							</div>
						</div>

						<div class="control-section">
							<h4>Teclas Especiales</h4>
							<div class="button-grid">
								<button
									class="btn-control"
									on:mousedown={() => sendManualKey(28, 1)}
									on:mouseup={() => sendManualKey(28, 0)}
								>
									Enter
								</button>
								<button
									class="btn-control"
									on:mousedown={() => sendManualKey(1, 1)}
									on:mouseup={() => sendManualKey(1, 0)}
								>
									Escape
								</button>
								<button
									class="btn-control"
									on:mousedown={() => sendManualKey(14, 1)}
									on:mouseup={() => sendManualKey(14, 0)}
								>
									Backspace
								</button>
								<button
									class="btn-control"
									on:mousedown={() => sendManualKey(15, 1)}
									on:mouseup={() => sendManualKey(15, 0)}
								>
									Tab
								</button>
								<button
									class="btn-control"
									on:mousedown={() => sendManualKey(57, 1)}
									on:mouseup={() => sendManualKey(57, 0)}
								>
									Space
								</button>
							</div>
						</div>

						<div class="control-section">
							<h4>Teclas de Flecha</h4>
							<div class="arrow-grid">
								<div></div>
								<button
									class="btn-control"
									on:mousedown={() => sendManualKey(103, 1)}
									on:mouseup={() => sendManualKey(103, 0)}
									>↑</button
								>
								<div></div>
								<button
									class="btn-control"
									on:mousedown={() => sendManualKey(105, 1)}
									on:mouseup={() => sendManualKey(105, 0)}
									>←</button
								>
								<button
									class="btn-control"
									on:mousedown={() => sendManualKey(108, 1)}
									on:mouseup={() => sendManualKey(108, 0)}
									>↓</button
								>
								<button
									class="btn-control"
									on:mousedown={() => sendManualKey(106, 1)}
									on:mouseup={() => sendManualKey(106, 0)}
									>→</button
								>
							</div>
						</div>

						<div class="control-section">
							<h4>Probar Tecla</h4>
							<div class="control-grid">
								<input
									type="text"
									bind:value={testKeyInput}
									placeholder="Ej: KeyA, Enter, Space"
									list="key-suggestions"
								/>
								<button class="btn-control" on:click={testKey}>
									Enviar
								</button>
							</div>
							<datalist id="key-suggestions">
								{#each Object.keys(LINUX_KEY_MAP) as key}
									<option value={key}></option>
								{/each}
							</datalist>
						</div>
					</div>
				{/if}
			</div>
		</div>
	{/if}
</main>

<style>
	:global(body) {
		background: linear-gradient(135deg, #667eea 0%, #764ba2 100%);
		margin: 0;
		padding: 0;
		min-height: 100vh;
	}

	main {
		font-family: -apple-system, BlinkMacSystemFont, "Segoe UI", Roboto,
			sans-serif;
		max-width: 1600px;
		margin: auto;
		padding: 20px;
	}

	/* ===== LOGIN ===== */
	.login-container {
		display: flex;
		align-items: center;
		justify-content: center;
		min-height: 80vh;
	}

	.login-card {
		background: white;
		border-radius: 20px;
		padding: 48px;
		width: 100%;
		max-width: 440px;
		box-shadow: 0 20px 60px rgba(0, 0, 0, 0.3);
	}

	.login-header {
		text-align: center;
		margin-bottom: 32px;
	}

	.logo-icon {
		width: 64px;
		height: 64px;
		color: #667eea;
		margin-bottom: 16px;
	}

	.login-header h1 {
		color: #2d3748;
		margin: 0 0 8px 0;
		font-size: 28px;
		font-weight: 700;
	}

	.subtitle {
		color: #718096;
		margin: 0;
		font-size: 14px;
	}

	.input-group {
		margin-bottom: 20px;
	}

	.input-group label {
		display: block;
		color: #4a5568;
		font-weight: 600;
		margin-bottom: 8px;
		font-size: 14px;
	}

	.input-group input {
		width: 100%;
		padding: 14px 16px;
		border: 2px solid #e2e8f0;
		border-radius: 10px;
		font-size: 15px;
		transition: all 0.2s;
		box-sizing: border-box;
	}

	.input-group input:focus {
		outline: none;
		border-color: #667eea;
		box-shadow: 0 0 0 3px rgba(102, 126, 234, 0.1);
	}

	.btn-primary {
		width: 100%;
		padding: 14px;
		background: linear-gradient(135deg, #667eea 0%, #764ba2 100%);
		color: white;
		border: none;
		border-radius: 10px;
		font-size: 16px;
		font-weight: 600;
		cursor: pointer;
		transition:
			transform 0.2s,
			box-shadow 0.2s;
		margin-top: 8px;
	}

	.btn-primary:hover {
		transform: translateY(-2px);
		box-shadow: 0 10px 20px rgba(102, 126, 234, 0.3);
	}

	.btn-primary:active {
		transform: translateY(0);
	}

	.error-message {
		display: flex;
		align-items: center;
		gap: 12px;
		background: #fff5f5;
		color: #c53030;
		padding: 14px 16px;
		border-radius: 10px;
		margin-top: 20px;
		border: 1px solid #feb2b2;
		font-size: 14px;
	}

	.error-message svg {
		width: 20px;
		height: 20px;
		flex-shrink: 0;
	}

	/* ===== DASHBOARD ===== */
	.dashboard {
		padding: 0;
	}

	header {
		display: flex;
		justify-content: space-between;
		align-items: center;
		background: white;
		padding: 24px 32px;
		border-radius: 16px;
		margin-bottom: 24px;
		box-shadow: 0 4px 6px rgba(0, 0, 0, 0.07);
	}

	.header-left {
		display: flex;
		align-items: center;
		gap: 16px;
	}

	.header-right {
		display: flex;
		gap: 12px;
	}

	header h2 {
		color: #2d3748;
		margin: 0;
		font-size: 24px;
		font-weight: 700;
	}

	.role-badge {
		padding: 6px 14px;
		border-radius: 20px;
		font-size: 13px;
		font-weight: 600;
	}

	.role-badge.control {
		background: #c6f6d5;
		color: #22543d;
	}

	.role-badge.view {
		background: #bee3f8;
		color: #2c5282;
	}

	.btn-secondary,
	.btn-danger {
		padding: 10px 20px;
		border: none;
		border-radius: 8px;
		cursor: pointer;
		font-size: 14px;
		font-weight: 600;
		transition: all 0.2s;
	}

	.btn-secondary {
		background: #edf2f7;
		color: #2d3748;
	}

	.btn-secondary:hover {
		background: #e2e8f0;
	}

	.btn-danger {
		background: #fc8181;
		color: white;
	}

	.btn-danger:hover {
		background: #f56565;
	}

	.stats-container {
		display: grid;
		grid-template-columns: repeat(auto-fit, minmax(250px, 1fr));
		gap: 20px;
		margin-bottom: 24px;
	}

	.stat-card {
		background: white;
		border-radius: 16px;
		padding: 24px;
		box-shadow: 0 4px 6px rgba(0, 0, 0, 0.07);
	}

	.stat-header {
		display: flex;
		justify-content: space-between;
		align-items: center;
		margin-bottom: 16px;
	}

	.stat-card h3 {
		margin: 0;
		color: #718096;
		font-size: 13px;
		text-transform: uppercase;
		letter-spacing: 1px;
		font-weight: 600;
	}

	.stat-value {
		font-size: 28px;
		font-weight: 700;
		color: #2d3748;
	}

	.stat-bar {
		height: 10px;
		background: #edf2f7;
		border-radius: 10px;
		overflow: hidden;
	}

	.stat-fill {
		height: 100%;
		border-radius: 10px;
		transition: width 0.5s ease;
	}

	.stat-fill.ram {
		background: linear-gradient(90deg, #667eea 0%, #764ba2 100%);
	}

	.stat-fill.cpu {
		background: linear-gradient(90deg, #f093fb 0%, #f5576c 100%);
	}

	.main-content {
		display: grid;
		grid-template-columns: 1fr;
		gap: 24px;
	}

	.screen-section {
		background: white;
		border-radius: 16px;
		padding: 24px;
		box-shadow: 0 4px 6px rgba(0, 0, 0, 0.07);
	}

	.screen-header {
		display: flex;
		justify-content: space-between;
		align-items: center;
		margin-bottom: 16px;
		padding-bottom: 16px;
		border-bottom: 2px solid #edf2f7;
	}

	.screen-header h3 {
		margin: 0;
		color: #2d3748;
		font-size: 18px;
		font-weight: 600;
	}

	.control-status {
		display: flex;
		align-items: center;
		gap: 12px;
	}

	.status-active {
		color: #22543d;
		font-weight: 600;
		font-size: 14px;
	}

	.status-inactive {
		color: #c53030;
		font-weight: 600;
		font-size: 14px;
	}

	.btn-small {
		padding: 6px 12px;
		background: #edf2f7;
		color: #2d3748;
		border: none;
		border-radius: 6px;
		cursor: pointer;
		font-size: 13px;
		font-weight: 600;
		transition: all 0.2s;
	}

	.btn-small:hover {
		background: #e2e8f0;
	}

	.screen-container {
		position: relative;
		border: 3px solid #e2e8f0;
		background: #1a1a1a;
		border-radius: 12px;
		overflow: hidden;
		box-shadow: 0 8px 16px rgba(0, 0, 0, 0.15);
	}

	canvas {
		width: 100%;
		height: auto;
		display: block;
		image-rendering: auto;
		image-rendering: crisp-edges;
		image-rendering: pixelated;
		cursor: pointer;
	}

	canvas.locked {
		cursor: none;
	}

	.canvas-overlay {
		position: absolute;
		top: 0;
		left: 0;
		right: 0;
		bottom: 0;
		background: rgba(0, 0, 0, 0.7);
		display: flex;
		align-items: center;
		justify-content: center;
		backdrop-filter: blur(4px);
		cursor: pointer;
		transition: opacity 0.3s;
	}

	.canvas-overlay:hover {
		background: rgba(0, 0, 0, 0.8);
	}

	.overlay-message {
		text-align: center;
		color: white;
		padding: 32px;
		pointer-events: none;
	}

	.overlay-message svg {
		width: 64px;
		height: 64px;
		margin-bottom: 16px;
		opacity: 0.9;
	}

	.overlay-message p {
		margin: 0 0 8px 0;
		font-size: 20px;
		font-weight: 600;
	}

	.overlay-message small {
		opacity: 0.8;
		font-size: 14px;
	}

	.command-feedback {
		margin-top: 12px;
		padding: 10px 16px;
		background: #c6f6d5;
		color: #22543d;
		border-radius: 8px;
		font-size: 13px;
		font-weight: 600;
		text-align: center;
		animation: fadeIn 0.3s;
	}

	@keyframes fadeIn {
		from {
			opacity: 0;
			transform: translateY(-10px);
		}
		to {
			opacity: 1;
			transform: translateY(0);
		}
	}

	/* ===== CONTROLES MANUALES ===== */
	.manual-controls {
		background: white;
		border-radius: 16px;
		padding: 24px;
		box-shadow: 0 4px 6px rgba(0, 0, 0, 0.07);
	}

	.manual-controls h3 {
		margin: 0 0 24px 0;
		color: #2d3748;
		font-size: 20px;
		font-weight: 700;
	}

	.control-section {
		margin-bottom: 28px;
		padding-bottom: 28px;
		border-bottom: 2px solid #edf2f7;
	}

	.control-section:last-child {
		margin-bottom: 0;
		padding-bottom: 0;
		border-bottom: none;
	}

	.control-section h4 {
		margin: 0 0 16px 0;
		color: #4a5568;
		font-size: 15px;
		font-weight: 600;
		text-transform: uppercase;
		letter-spacing: 0.5px;
	}

	.control-grid {
		display: grid;
		grid-template-columns: 1fr 1fr auto;
		gap: 12px;
		align-items: center;
	}

	.input-group-inline {
		display: flex;
		align-items: center;
		gap: 8px;
	}

	.input-group-inline label {
		color: #4a5568;
		font-weight: 600;
		font-size: 14px;
		min-width: 24px;
	}

	.input-group-inline input,
	.control-section input[type="number"],
	.control-section input[type="text"] {
		flex: 1;
		padding: 10px 12px;
		border: 2px solid #e2e8f0;
		border-radius: 8px;
		font-size: 14px;
		transition: all 0.2s;
	}

	.control-section input:focus {
		outline: none;
		border-color: #667eea;
		box-shadow: 0 0 0 3px rgba(102, 126, 234, 0.1);
	}

	.button-grid {
		display: grid;
		grid-template-columns: repeat(auto-fit, minmax(140px, 1fr));
		gap: 12px;
	}

	.btn-control {
		padding: 12px 16px;
		background: linear-gradient(135deg, #667eea 0%, #764ba2 100%);
		color: white;
		border: none;
		border-radius: 8px;
		cursor: pointer;
		font-size: 14px;
		font-weight: 600;
		transition: all 0.2s;
		user-select: none;
	}

	.btn-control:hover {
		transform: translateY(-2px);
		box-shadow: 0 6px 12px rgba(102, 126, 234, 0.3);
	}

	.btn-control:active {
		transform: translateY(0);
		box-shadow: 0 2px 4px rgba(102, 126, 234, 0.3);
	}

	.arrow-grid {
		display: grid;
		grid-template-columns: repeat(3, 80px);
		gap: 8px;
		justify-content: center;
		margin-top: 8px;
	}

	.arrow-grid .btn-control {
		aspect-ratio: 1;
		font-size: 20px;
		padding: 0;
	}

	/* En la sección de RESPONSIVE, reemplaza o agrega esto: */

	@media (max-width: 768px) {
		main {
			padding: 8px; /* Reducir padding en móviles */
		}

		.login-card {
			padding: 32px 24px;
		}

		header {
			flex-direction: column;
			gap: 16px;
			align-items: stretch;
			padding: 16px; /* Reducir padding del header */
		}

		.header-left,
		.header-right {
			flex-direction: column;
			gap: 12px;
		}

		.screen-section {
			padding: 12px; /* Reducir padding de la sección de pantalla */
		}

		.screen-header {
			flex-direction: column;
			align-items: flex-start;
			gap: 12px;
			font-size: 14px; /* Texto más pequeño */
		}

		.screen-header h3 {
			font-size: 16px; /* Reducir tamaño del título */
		}

		.stats-container {
			gap: 12px; /* Reducir espacio entre stats */
			margin-bottom: 12px;
		}

		.stat-card {
			padding: 16px; /* Stats más compactos */
		}

		.screen-container {
			border-width: 2px; /* Borde más delgado */
		}

		.control-grid {
			grid-template-columns: 1fr;
		}

		.button-grid {
			grid-template-columns: 1fr;
		}

		.arrow-grid {
			grid-template-columns: repeat(3, 1fr);
		}

		.manual-controls {
			padding: 16px; /* Controles más compactos */
		}
	}

	/* Para pantallas MUY pequeñas (móviles en vertical) */
	@media (max-width: 480px) {
		main {
			padding: 4px;
		}

		header {
			padding: 12px;
			margin-bottom: 12px;
		}

		.stats-container {
			grid-template-columns: 1fr; /* Stats en columna en móviles pequeños */
		}

		.screen-section {
			padding: 8px;
		}

		.overlay-message {
			padding: 16px;
		}

		.overlay-message p {
			font-size: 16px;
		}

		.overlay-message svg {
			width: 48px;
			height: 48px;
		}
	}
</style>
