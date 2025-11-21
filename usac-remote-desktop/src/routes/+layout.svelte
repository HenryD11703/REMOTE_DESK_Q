<script>
	import Header from "./Header.svelte";
	import "../app.css";

	let { children } = $props();
</script>

<div class="app">
	<Header />

	<main>
		{@render children()}
	</main>

	<footer>
		<p>
			USACLinux Remote Desktop © 2025 | Sistema de Control Remoto Seguro
		</p>
	</footer>
</div>

<style>
	.app {
		display: flex;
		flex-direction: column;
		min-height: 100vh;
		background: linear-gradient(135deg, #667eea 0%, #764ba2 100%);
	}

	main {
		flex: 1;
		display: flex;
		flex-direction: column;
		padding: 0;
		width: 100%;
		margin: 0 auto;
		box-sizing: border-box;
	}

	footer {
		background: rgba(255, 255, 255, 0.1);
		backdrop-filter: blur(10px);
		border-top: 1px solid rgba(255, 255, 255, 0.2);
		display: flex;
		justify-content: center;
		align-items: center;
		padding: 16px;
		margin-top: 20px;
	}

	footer p {
		color: white;
		margin: 0;
		font-size: 14px;
		font-weight: 500;
		text-align: center;
	}

	@media (max-width: 480px) {
		footer {
			padding: 12px;
		}

		footer p {
			font-size: 12px;
		}
	}
</style>
