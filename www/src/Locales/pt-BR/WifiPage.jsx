export default {
	'header-text': 'Configuração de Wi-Fi',
	'intro-text':
		'Permite abrir esta página em um celular ou computador da sua rede enquanto a placa está no modo web-config. O Wi-Fi fica desligado durante o jogo. As mudanças valem depois de reiniciar.',
	'band-text':
		'Use uma rede de 2,4 GHz. A placa não enxerga redes de 5 GHz. Depois de conectar, abra http://gp2040-ce.local ou o endereço mostrado acima.',
	'security-text':
		'O PIN e esta página trafegam na sua rede sem criptografia. Use um PIN que você não usa em nenhum outro lugar.',
	'not-supported': 'Esta placa não permite a configuração web por Wi-Fi.',
	'usb-only':
		'Você abriu esta página pelo Wi-Fi. Para mudar estas opções, ligue a placa a um computador por USB e abra http://192.168.7.1.',
	'enabled-label': 'Ativar a configuração web por Wi-Fi',
	'ssid-label': 'Nome da rede (SSID)',
	'ssid-error':
		'Digite o nome da rede exatamente como aparece no roteador, com até 32 caracteres. Letras acentuadas contam como duas ou mais.',
	'open-network-label': 'Esta rede não tem senha',
	'password-label': 'Senha da rede',
	'password-error': 'A senha precisa ter de 8 a 63 caracteres.',
	'password-missing-error':
		'Digite a senha desta rede ou marque que ela não tem senha.',
	'pin-label': 'PIN',
	'pin-help':
		'Ele será pedido quando você abrir esta página pelo Wi-Fi. Se esquecer, defina outro aqui pelo USB.',
	'pin-error': 'Escolha um PIN com 6 a 32 letras ou números.',
	'unchanged-placeholder': 'Deixe em branco para manter o atual',
	'status-header': 'Estado do Wi-Fi',
	'status-ip': 'Endereço IP',
	'status-mac': 'Endereço MAC',
	'status-signal': 'Sinal',
	'status-dbm': '{{value}} dBm',
	'state-off': 'Desligado',
	'state-connecting': 'Conectando',
	'state-connected': 'Conectado',
	'state-error': 'Sem conexão',
	'error-radio':
		'O rádio não iniciou. Desligue a placa da energia e tente de novo.',
	'error-auth':
		'A rede recusou a senha. Digite a senha de novo, salve e reinicie.',
	'error-not-found':
		'Rede não encontrada. Confira o nome, se ela é de 2,4 GHz e se a placa está ao alcance. Nova tentativa a cada 10 segundos.',
	'error-failed':
		'Não foi possível entrar na rede. Confira a senha e o sinal. Nova tentativa a cada 10 segundos.',
	'error-lost': 'A conexão caiu. Nova tentativa a cada 10 segundos.',
	'error-subnet':
		'Esta rede usa os mesmos endereços da conexão USB (192.168.7.x). Mude a faixa de endereços no roteador e reinicie a placa.',
	'login-title': 'Digite o PIN',
	'login-text': 'Use o PIN que você escolheu na página Wi-Fi.',
	'login-button': 'Continuar',
	'login-checking': 'Verificando...',
	'login-wrong-pin':
		'O PIN não é esse. Tente de novo ou defina outro pelo USB.',
	'login-locked':
		'Muitas tentativas erradas. Tente de novo em {{seconds}} segundos.',
	'login-unreachable':
		'A placa não respondeu. Confira se ela ainda está no modo web-config e tente de novo.',
};
