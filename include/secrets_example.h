// YOUR EMBEDED DEVICE MAC
static uint8_t mac_mcu[6] = {0x00, 0x04, 0xA3, 0x00, 0x00, 0x00};
// YOUR EMBEDED DEVICE LOCAL IP
static uint8_t ip_mcu[4]  = {192, 168, 0, 2};
// YOUR EMBEDED DEVICE RUNNING SERVER LISTENING PORT
static uint16_t port_mcu = 80;
// YOUR LOCAL AREA NETWORK ROUTER LOCAL IP
static uint8_t ip_gateway[4] = {192, 168, 0, 1};
// YOUR REMOTE SERVER IP. USED TO HASH YOUR EMBEDED DEVICE PUBLIC IP
static uint8_t ip_target_server[4] = {255, 254, 253, 252};
// EPHEMERAL PORT FOR OUTGOING CONNECTIONS TO YOUR REMOTE SERVER
static uint16_t local_port = 90;
// PASSWORD TO IGNORE MALICIOUS REQUESTS RECEIVED
static constexpr char password[] = "PASSWORD";
static constexpr char http_request[] = 	"GET /hashMyIP.php?password=PASSWORD HTTP/1.1\r\n"
									"Host: example.com\r\n"
									"Connection: close\r\n\r\n";