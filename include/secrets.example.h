// YOUR EMBEDED DEVICE MAC
static uint8_t macMCU[6] = {0x00, 0x04, 0xA3, 0x00, 0x00, 0x00};
// YOUR EMBEDED DEVICE LOCAL IP
static uint8_t ipMCU[4]  = {192, 168, 0, 2};
// YOUR EMBEDED DEVICE RUNNING SERVER LISTENING PORT
static uint16_t portMCU = 80;
// YOUR LOCAL AREA NETWORK ROUTER LOCAL IP
static uint8_t ipGateway[4] = {192, 168, 0, 1};
// YOUR REMOTE SERVER IP. USED TO HASH YOUR EMBEDED DEVICE PUBLIC IP
static uint8_t ipTargetServer[4] = {255, 254, 253, 252};
// EPHEMERAL PORT FOR OUTGOING CONNECTIONS TO YOUR REMOTE SERVER
static uint16_t localPort = 90;
// PASSWORD TO IGNORE MALICIOUS REQUESTS RECEIVED
static constexpr char password[] = "PASSWORD";
static constexpr char httpReq[] = 	"GET /hashMyIP.php?password=PASSWORD HTTP/1.1\r\n"
					"Host: example.com\r\n"
					"Connection: close\r\n\r\n";







					I2C-Lights-Controller Private
Firmware for SAME53 devices that uses the GMAC and I2C peripherals to control house devices