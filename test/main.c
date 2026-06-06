/**
 * @file       main.c
 * @brief      Interactive test application for the FingerPrint Module (fpm)
 *
 *             Opens a serial port to the sensor and presents a menu that lets
 *             the tester exercise all fpm library operations.
 *
 *             Usage: ./fpm_test [serial-port]
 *             Default serial port: /dev/ttyUSB0
 *
 * @author     Tom Christ
 * @copyright  Copyright (c) 2026 Tom Christ; MIT License
 * @date       2026-06-04
 *
 * @version    0.1  Initial Version
 */
/******************************************************************************/
/*** Include files                                                            */
/******************************************************************************/
#include "fpm.h"
#include "sensor_driver_r503_cfg.h"
#include <errno.h>
#include <fcntl.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/select.h>
#include <termios.h>
#include <unistd.h>

/******************************************************************************/
/*** Defines                                                                  */
/******************************************************************************/
/**
 * @brief Default serial port path
 */
#define DEFAULT_SERIAL_PORT "/dev/ttyUSB0"

/**
 * @brief Per-read-call timeout in seconds.
 *
 *        Long enough for the user to place their finger during enrollment/scan.
 */
#define UART_READ_TIMEOUT_SEC ((uint32_t)30)

/**
 * @name ANSI escape sequences
 * @{
 */
#define ESC_RESET  "\033[0m"
#define ESC_BOLD   "\033[1m"
#define ESC_DIM    "\033[2m"
#define ESC_RED    "\033[31m"
#define ESC_GREEN  "\033[32m"
#define ESC_YELLOW "\033[33m"
#define ESC_CYAN   "\033[36m"
#define ESC_CLEAR  "\033[2J\033[H"
/** @} */

/******************************************************************************/
/*** Local variables                                                          */
/******************************************************************************/
/**
 * @brief File descriptor of the open serial port
 */
static int s_serial_fd = -1;

/******************************************************************************/
/*** Local function prototypes                                                */
/******************************************************************************/
static fpm_RC_t uart_write_bytes(const uint8_t *const i_buf,
                                 const uint32_t i_buf_size);
static fpm_RC_t uart_read_bytes(uint8_t *const o_buf,
                                const uint32_t i_buf_size,
                                uint32_t *const o_bytes_read);
static int      serial_open(const char *i_port);
static void     serial_close(void);
static void     print_header(const char *i_port);
static void     print_ok(const char *i_msg);
static void     print_err(const char *i_prefix, fpm_RC_t i_rc);
static void     wait_for_enter(void);
static void     run_test_communication(void);
static void     run_add_fingerprint(void);
static void     run_scan_fingerprint(void);
static void     run_delete_fingerprint(void);
static void     run_delete_all(void);
static void     run_led_test(void);
static void     run_add_fingerprint_meta(void);
static void     run_scan_fingerprint_meta(void);
static void     run_list_fingerprints(void);
static void     run_edit_fingerprint_meta(void);
static void     run_delete_by_uuid(void);

/******************************************************************************/
/*** UART callbacks                                                           */
/******************************************************************************/

static fpm_RC_t uart_write_bytes(const uint8_t *const i_buf,
                                 const uint32_t i_buf_size)
{
  ssize_t written = write(s_serial_fd, i_buf, (size_t)i_buf_size);
  if (written < 0 || (uint32_t)written != i_buf_size)
  {
    return FPM_RC_ERR_COMMUNICATION;
  }
  return FPM_RC_OK;
}
/******************************************************************************/

static fpm_RC_t uart_read_bytes(uint8_t *const o_buf,
                                const uint32_t i_buf_size,
                                uint32_t *const o_bytes_read)
{
  *o_bytes_read = 0;
  uint32_t total = 0;

  while (total < i_buf_size)
  {
    /* Wait for data with per-call timeout */
    fd_set readfds;
    FD_ZERO(&readfds);
    FD_SET(s_serial_fd, &readfds);

    struct timeval tv;
    tv.tv_sec  = (long)UART_READ_TIMEOUT_SEC;
    tv.tv_usec = 0;

    int ret = select(s_serial_fd + 1, &readfds, NULL, NULL, &tv);
    if (ret < 0)
    {
      return FPM_RC_ERR_COMMUNICATION;
    }
    if (ret == 0)
    {
      /* Timeout elapsed before any byte arrived */
      return FPM_RC_ERR_COMMUNICATION;
    }

    ssize_t n = read(s_serial_fd, o_buf + total, (size_t)(i_buf_size - total));
    if (n < 0)
    {
      return FPM_RC_ERR_COMMUNICATION;
    }
    if (n == 0)
    {
      /* select() said ready but read returned 0 — treat as timeout */
      return FPM_RC_ERR_COMMUNICATION;
    }

    total += (uint32_t)n;
  }

  *o_bytes_read = total;
  return FPM_RC_OK;
}
/******************************************************************************/

/******************************************************************************/
/*** Serial port setup                                                        */
/******************************************************************************/

static int serial_open(const char *i_port)
{
  struct termios tty;
  memset(&tty, 0, sizeof(tty));

  int fd = open(i_port, O_RDWR | O_NOCTTY | O_SYNC);
  if (fd < 0)
  {
    fprintf(stderr, "Error opening %s: %s\n", i_port, strerror(errno));
    return -1;
  }

  if (tcgetattr(fd, &tty) != 0)
  {
    fprintf(stderr, "tcgetattr error: %s\n", strerror(errno));
    close(fd);
    return -1;
  }

  cfsetospeed(&tty, B57600);
  cfsetispeed(&tty, B57600);

  /* 8 data bits */
  tty.c_cflag = (tty.c_cflag & ~CSIZE) | CS8;

  /* No parity, 1 stop bit, no hardware flow control, enable receiver */
  tty.c_cflag &= ~(PARENB | PARODD | CSTOPB | CRTSCTS);
  tty.c_cflag |= CLOCAL | CREAD;

  /* No software flow control, disable input processing */
  tty.c_iflag &= ~(IXON | IXOFF | IXANY | IGNBRK | BRKINT |
                   PARMRK | ISTRIP | INLCR | IGNCR | ICRNL);

  /* Raw output */
  tty.c_oflag &= ~OPOST;

  /* Raw input, no echo, no signals */
  tty.c_lflag &= ~(ECHO | ECHONL | ICANON | ISIG | IEXTEN);

  /* Non-blocking reads; blocking handled through select() in uart_read_bytes */
  tty.c_cc[VMIN]  = 0;
  tty.c_cc[VTIME] = 0;

  if (tcsetattr(fd, TCSANOW, &tty) != 0)
  {
    fprintf(stderr, "tcsetattr error: %s\n", strerror(errno));
    close(fd);
    return -1;
  }

  /* Flush any stale data from previous sessions */
  tcflush(fd, TCIOFLUSH);

  return fd;
}
/******************************************************************************/

static void serial_close(void)
{
  if (s_serial_fd >= 0)
  {
    close(s_serial_fd);
    s_serial_fd = -1;
  }
}
/******************************************************************************/

/******************************************************************************/
/*** Helpers                                                                  */
/******************************************************************************/

static void print_header(const char *i_port)
{
  printf(ESC_CLEAR);
  printf(ESC_CYAN ESC_BOLD
         "  ╔══════════════════════════════════════╗\n"
         "  ║     FingerPrint Module Test App      ║\n"
         "  ╚══════════════════════════════════════╝\n"
         ESC_RESET);
  printf(ESC_DIM "  %s\n" ESC_RESET "\n", i_port);
}
/******************************************************************************/

static void print_ok(const char *i_msg)
{
  printf(ESC_GREEN ESC_BOLD "  ✓ " ESC_RESET ESC_GREEN "%s" ESC_RESET "\n", i_msg);
}
/******************************************************************************/

static void print_err(const char *i_prefix, fpm_RC_t i_rc)
{
  const char *detail;
  switch (i_rc)
  {
  case FPM_RC_ERROR:            detail = "unspecified error";   break;
  case FPM_RC_INVALID_ARG:      detail = "invalid argument";    break;
  case FPM_RC_INVALID_CFG:      detail = "invalid config";      break;
  case FPM_RC_NOT_INITIALIZED:  detail = "not initialized";     break;
  case FPM_RC_NO_FINGER:        detail = "no finger detected";  break;
  case FPM_RC_NO_MATCH:         detail = "no match found";      break;
  case FPM_RC_ERR_COMMUNICATION: detail = "communication error"; break;
  case FPM_RC_ERR_SENSOR:        detail = "sensor error";        break;
  default:                      detail = "unknown error";       break;
  }
  printf(ESC_RED ESC_BOLD "  ✗ " ESC_RESET ESC_RED "%s: %s" ESC_RESET "\n",
         i_prefix, detail);
}
/******************************************************************************/

static void wait_for_enter(void)
{
  int c;
  while ((c = getchar()) != '\n' && c != EOF) {}
}
/******************************************************************************/

/******************************************************************************/
/*** Test operations                                                          */
/******************************************************************************/

static void run_test_communication(void)
{
  printf("\n  Testing sensor communication...\n");
  fpm_set_led(FPM_LED_SCANNING);
  fpm_RC_t rc = fpm_test_communication();
  if (rc == FPM_RC_OK)
  {
    fpm_set_led(FPM_LED_OP_SUCCESS);
    print_ok("Sensor is operational.");
  }
  else
  {
    fpm_set_led(FPM_LED_ERROR_1);
    print_err("Communication test failed", rc);
  }
}
/******************************************************************************/

static void run_add_fingerprint(void)
{
  fpm_RC_t rc;
  uint16_t id = 0;

  /* — Scan 1 — */
  fpm_set_led(FPM_LED_AWAITING_FINGER);
  printf("\n");
  printf(ESC_YELLOW "  Place finger on sensor and press Enter to proceed..." ESC_RESET);
  fflush(stdout);
  wait_for_enter();

  fpm_set_led(FPM_LED_SCANNING);
  printf("  Scanning (1/2)...\n");
  rc = fpm_enroll_scan(1);
  if (rc != FPM_RC_OK)
  {
    fpm_set_led(FPM_LED_ERROR_1);
    print_err("First scan failed", rc);
    return;
  }
  fpm_set_led(FPM_LED_OP_SUCCESS);
  print_ok("First scan captured.");

  /* — Scan 2 — */
  fpm_set_led(FPM_LED_AWAITING_FINGER);
  printf("\n");
  printf(ESC_YELLOW "  Remove finger, place it again and press Enter to proceed..." ESC_RESET);
  fflush(stdout);
  wait_for_enter();

  fpm_set_led(FPM_LED_SCANNING);
  printf("  Scanning (2/2)...\n");
  rc = fpm_enroll_scan(2);
  if (rc != FPM_RC_OK)
  {
    fpm_set_led(FPM_LED_ERROR_1);
    print_err("Second scan failed", rc);
    return;
  }
  print_ok("Second scan captured.");

  /* — Commit — */
  printf("  Generating fingerprint...\n");
  rc = fpm_enroll_commit(&id);
  if (rc != FPM_RC_OK)
  {
    fpm_set_led(FPM_LED_ERROR_1);
    print_err("Enrollment failed", rc);
    return;
  }
  fpm_set_led(FPM_LED_OP_SUCCESS);
  printf(ESC_GREEN ESC_BOLD "  ✓ " ESC_RESET ESC_GREEN
         "Fingerprint stored at ID: %u" ESC_RESET "\n", (unsigned int)id);
}
/******************************************************************************/

static void run_scan_fingerprint(void)
{
  uint16_t id    = 0;
  uint16_t score = 0;

  fpm_set_led(FPM_LED_AWAITING_FINGER);
  printf("\n");
  printf(ESC_YELLOW "  Place finger on sensor and press Enter to proceed..." ESC_RESET);
  fflush(stdout);
  wait_for_enter();

  fpm_set_led(FPM_LED_SCANNING);
  printf("  Scanning...\n");
  fpm_RC_t rc = fpm_scan_fingerprint(&id, &score);

  if (rc == FPM_RC_NO_MATCH)
  {
    fpm_set_led(FPM_LED_SCAN_FAILED);
    printf(ESC_YELLOW "  No match found." ESC_RESET "\n");
    return;
  }
  if (rc != FPM_RC_OK)
  {
    fpm_set_led(FPM_LED_ERROR_1);
    print_err("Scan failed", rc);
    return;
  }
  fpm_set_led(FPM_LED_SCAN_SUCCESS);
  printf(ESC_GREEN ESC_BOLD "  ✓ " ESC_RESET ESC_GREEN
         "Match found — ID: %u, score: %u" ESC_RESET "\n",
         (unsigned int)id, (unsigned int)score);
}
/******************************************************************************/

static void run_delete_fingerprint(void)
{
  unsigned int id = 0;

  printf("\n  Enter fingerprint ID to delete: ");
  if (scanf("%u", &id) != 1)
  {
    printf(ESC_RED "  Invalid input." ESC_RESET "\n");
    wait_for_enter();
    return;
  }
  wait_for_enter(); /* consume trailing newline from scanf */

  fpm_set_led(FPM_LED_SCANNING);
  fpm_RC_t rc = fpm_delete_fingerprint((uint16_t)id);
  if (rc != FPM_RC_OK)
  {
    fpm_set_led(FPM_LED_ERROR_1);
    print_err("Delete failed", rc);
    return;
  }
  fpm_set_led(FPM_LED_OP_SUCCESS);
  printf(ESC_GREEN ESC_BOLD "  ✓ " ESC_RESET ESC_GREEN
         "Fingerprint ID %u deleted." ESC_RESET "\n", id);
}
/******************************************************************************/

static void run_delete_all(void)
{
  char confirm = 0;

  printf("\n");
  printf(ESC_RED "  Delete ALL fingerprints? This cannot be undone. (y/N): " ESC_RESET);
  if (scanf(" %c", &confirm) != 1 || (confirm != 'y' && confirm != 'Y'))
  {
    printf("  Aborted.\n");
    wait_for_enter();
    return;
  }
  wait_for_enter(); /* consume trailing newline from scanf */

  fpm_set_led(FPM_LED_SCANNING);
  fpm_RC_t rc = fpm_delete_all_fingerprints();
  if (rc != FPM_RC_OK)
  {
    fpm_set_led(FPM_LED_ERROR_1);
    print_err("Delete all failed", rc);
    return;
  }
  fpm_set_led(FPM_LED_OP_SUCCESS);
  print_ok("All fingerprints deleted.");
}
/******************************************************************************/

static void run_led_test(void)
{
  static const struct
  {
    fpm_led_state_t state;
    const char     *label;
  } entries[] = {
    { FPM_LED_AWAITING_FINGER, "Awaiting finger"          },
    { FPM_LED_SCANNING,        "Scanning"                 },
    { FPM_LED_OP_SUCCESS,      "Operation success"        },
    { FPM_LED_SCAN_SUCCESS,    "Scan success"             },
    { FPM_LED_SCAN_FAILED,     "Scan failed"              },
    { FPM_LED_ERROR_1,         "Error 1 (1 blink)"        },
    { FPM_LED_ERROR_2,         "Error 2 (2 blinks)"       },
    { FPM_LED_ERROR_3,         "Error 3 (3 blinks)"       },
    { FPM_LED_ERROR_4,         "Error 4 (4 blinks)"       },
    { FPM_LED_ERROR_5,         "Error 5 (5 blinks)"       },
    { FPM_LED_DIAG_1,          "Diagnostic 1"             },
    { FPM_LED_DIAG_2,          "Diagnostic 2"             },
  };
  static const int entry_count = (int)(sizeof(entries) / sizeof(entries[0]));

  int      choice   = -1;
  int      last_idx = -1;  /* index of the last successfully set entry; -1 = none */
  fpm_RC_t last_rc  = FPM_RC_OK;

  while (choice != 0)
  {
    printf(ESC_CLEAR);
    printf(ESC_CYAN ESC_BOLD
           "  ╔══════════════════════════════════════╗\n"
           "  ║          LED Notification Test       ║\n"
           "  ╚══════════════════════════════════════╝\n"
           ESC_RESET "\n");

    for (int i = 0; i < entry_count; i++)
    {
      if (i == last_idx && last_rc == FPM_RC_OK)
      {
        printf(ESC_YELLOW ESC_BOLD "→ [%2d]" ESC_RESET
               ESC_YELLOW "  %s" ESC_RESET "\n", i + 1, entries[i].label);
      }
      else
      {
        printf(ESC_BOLD "  [%2d]" ESC_RESET "  %s\n", i + 1, entries[i].label);
      }
    }
    printf(ESC_BOLD "  [ 0]" ESC_RESET "  LED off / Back to main menu\n");

    /* status line */
    printf("\n");
    if (last_idx >= 0)
    {
      if (last_rc == FPM_RC_OK)
        printf(ESC_DIM "  Active: %s" ESC_RESET "\n", entries[last_idx].label);
      else
        print_err("Last set failed", last_rc);
    }
    else
    {
      printf("\n"); /* keep layout stable before first selection */
    }

    printf("\n" ESC_YELLOW ESC_BOLD "  > " ESC_RESET);

    if (scanf("%d", &choice) != 1)
    {
      wait_for_enter();
      choice = -1;
      continue;
    }
    wait_for_enter();

    if (choice == 0)
    {
      fpm_set_led(FPM_LED_OFF);
      break;
    }

    if (choice < 1 || choice > entry_count)
    {
      continue; /* invalid input — just redraw */
    }

    const int idx = choice - 1;
    last_rc  = fpm_set_led(entries[idx].state);
    last_idx = idx;
  }
}
/******************************************************************************/

static void run_add_fingerprint_meta(void)
{
  fpm_RC_t         rc;
  uint16_t         id = 0;
  fpm_fingerprint_meta_t meta = {0};
  unsigned int     val = 0;

  /* — Scan 1 — */
  fpm_set_led(FPM_LED_AWAITING_FINGER);
  printf("\n");
  printf(ESC_YELLOW "  Place finger on sensor and press Enter to proceed..." ESC_RESET);
  fflush(stdout);
  wait_for_enter();

  fpm_set_led(FPM_LED_SCANNING);
  printf("  Scanning (1/2)...\n");
  rc = fpm_enroll_scan(1);
  if (rc != FPM_RC_OK)
  {
    fpm_set_led(FPM_LED_ERROR_1);
    print_err("First scan failed", rc);
    return;
  }
  fpm_set_led(FPM_LED_OP_SUCCESS);
  print_ok("First scan captured.");

  /* — Scan 2 — */
  fpm_set_led(FPM_LED_AWAITING_FINGER);
  printf("\n");
  printf(ESC_YELLOW "  Remove finger, place it again and press Enter to proceed..." ESC_RESET);
  fflush(stdout);
  wait_for_enter();

  fpm_set_led(FPM_LED_SCANNING);
  printf("  Scanning (2/2)...\n");
  rc = fpm_enroll_scan(2);
  if (rc != FPM_RC_OK)
  {
    fpm_set_led(FPM_LED_ERROR_1);
    print_err("Second scan failed", rc);
    return;
  }
  print_ok("Second scan captured.");

  /* — Commit — */
  printf("  Generating fingerprint...\n");
  rc = fpm_enroll_commit(&id);
  if (rc != FPM_RC_OK)
  {
    fpm_set_led(FPM_LED_ERROR_1);
    print_err("Enrollment failed", rc);
    return;
  }
  print_ok("Fingerprint stored.");

  /* — Metadata — */
  printf("\n");
  printf("  Function code (0-31):  "); if (scanf("%u", &val) == 1) { meta.function_code = (uint8_t)(val & 0x1Fu); } wait_for_enter();
  printf("  Finger ID     (0-15):  "); if (scanf("%u", &val) == 1) { meta.finger_id     = (uint8_t)(val & 0x0Fu); } wait_for_enter();
  printf("  UUID          (0-127): "); if (scanf("%u", &val) == 1) { meta.uuid          = (uint8_t)(val & 0x7Fu); } wait_for_enter();

  rc = fpm_write_fingerprint_meta(id, &meta);
  if (rc != FPM_RC_OK)
  {
    fpm_set_led(FPM_LED_ERROR_1);
    print_err("Writing metadata failed", rc);
    return;
  }
  fpm_set_led(FPM_LED_OP_SUCCESS);
  printf(ESC_GREEN ESC_BOLD "  ✓ " ESC_RESET ESC_GREEN
         "Stored at ID: %u  (func=%u  finger=%u  uuid=%u)" ESC_RESET "\n",
         (unsigned)id, (unsigned)meta.function_code,
         (unsigned)meta.finger_id, (unsigned)meta.uuid);
}
/******************************************************************************/

static void run_scan_fingerprint_meta(void)
{
  uint16_t            id    = 0;
  uint16_t            score = 0;
  fpm_fingerprint_meta_t meta  = {0};

  fpm_set_led(FPM_LED_AWAITING_FINGER);
  printf("\n");
  printf(ESC_YELLOW "  Place finger on sensor and press Enter to proceed..." ESC_RESET);
  fflush(stdout);
  wait_for_enter();

  fpm_set_led(FPM_LED_SCANNING);
  printf("  Scanning...\n");
  fpm_RC_t rc = fpm_scan_fingerprint(&id, &score);

  if (rc == FPM_RC_NO_MATCH)
  {
    fpm_set_led(FPM_LED_SCAN_FAILED);
    printf(ESC_YELLOW "  No match found." ESC_RESET "\n");
    return;
  }
  if (rc != FPM_RC_OK)
  {
    fpm_set_led(FPM_LED_ERROR_1);
    print_err("Scan failed", rc);
    return;
  }
  fpm_set_led(FPM_LED_SCAN_SUCCESS);
  rc = fpm_read_fingerprint_meta(id, &meta);
  if (rc != FPM_RC_OK)
  {
    printf(ESC_GREEN ESC_BOLD "  ✓ " ESC_RESET ESC_GREEN
           "Match — ID: %u  score: %u  (no metadata)" ESC_RESET "\n",
           (unsigned)id, (unsigned)score);
    return;
  }
  printf(ESC_GREEN ESC_BOLD "  ✓ " ESC_RESET ESC_GREEN
         "Match — ID: %u  score: %u  func: %u  finger: %u  uuid: %u"
         ESC_RESET "\n",
         (unsigned)id, (unsigned)score,
         (unsigned)meta.function_code, (unsigned)meta.finger_id,
         (unsigned)meta.uuid);
}
/******************************************************************************/

static void run_list_fingerprints(void)
{
  static fpm_fingerprint_entry_t entries[256];
  uint16_t count = 0;

  printf("\n  Reading notepad...\n");
  fpm_RC_t rc = fpm_list_fingerprints(entries, 256, &count);
  if (rc != FPM_RC_OK)
  {
    print_err("List failed", rc);
    return;
  }
  if (count == 0)
  {
    printf(ESC_DIM "  No metadata entries found." ESC_RESET "\n");
    return;
  }

  printf(ESC_BOLD "  %-6s %-10s %-10s %-6s" ESC_RESET "\n",
         "ID", "FuncCode", "FingerID", "UUID");
  printf(ESC_DIM "  ──────────────────────────────────" ESC_RESET "\n");
  for (uint16_t i = 0; i < count; i++)
  {
    printf("  %-6u %-10u %-10u %-6u\n",
           (unsigned)entries[i].id,
           (unsigned)entries[i].meta.function_code,
           (unsigned)entries[i].meta.finger_id,
           (unsigned)entries[i].meta.uuid);
  }
  printf(ESC_DIM "  %u entr%s total." ESC_RESET "\n",
         (unsigned)count, count == 1 ? "y" : "ies");
}
/******************************************************************************/

static void run_edit_fingerprint_meta(void)
{
  unsigned int        id  = 0;
  unsigned int        val = 0;
  fpm_fingerprint_meta_t meta = {0};

  printf("\n  Fingerprint ID to edit: ");
  if (scanf("%u", &id) != 1) { wait_for_enter(); return; }
  wait_for_enter();

  printf("  Function code (0-31):  "); if (scanf("%u", &val) == 1) { meta.function_code = (uint8_t)(val & 0x1Fu); } wait_for_enter();
  printf("  Finger ID     (0-15):  "); if (scanf("%u", &val) == 1) { meta.finger_id     = (uint8_t)(val & 0x0Fu); } wait_for_enter();
  printf("  UUID          (0-127): "); if (scanf("%u", &val) == 1) { meta.uuid          = (uint8_t)(val & 0x7Fu); } wait_for_enter();

  fpm_RC_t rc = fpm_write_fingerprint_meta((uint16_t)id, &meta);
  if (rc != FPM_RC_OK)
  {
    print_err("Edit failed", rc);
    return;
  }
  print_ok("Metadata updated.");
}
/******************************************************************************/

static void run_delete_by_uuid(void)
{
  unsigned int uuid = 0;

  printf("\n  UUID to delete (0-127): ");
  if (scanf("%u", &uuid) != 1) { wait_for_enter(); return; }
  wait_for_enter();

  fpm_set_led(FPM_LED_SCANNING);
  fpm_RC_t rc = fpm_delete_by_uuid((uint8_t)(uuid & 0x7Fu));
  if (rc != FPM_RC_OK)
  {
    fpm_set_led(FPM_LED_ERROR_1);
    print_err("Delete by UUID failed", rc);
    return;
  }
  fpm_set_led(FPM_LED_OP_SUCCESS);
  print_ok("Done.");
}
/******************************************************************************/

/******************************************************************************/
/*** Entry point                                                              */
/******************************************************************************/

int main(int argc, char *argv[])
{
  const char *port = (argc > 1) ? argv[1] : DEFAULT_SERIAL_PORT;

  printf("Opening %s...\n", port);
  s_serial_fd = serial_open(port);
  if (s_serial_fd < 0)
  {
    return 1;
  }

  const fpm_r503_cfg_t sensor_cfg = {
    .module_address  = FPM_R503_DEFAULT_ADDRESS,
    .module_password = FPM_R503_DEFAULT_PASSWORD,
  };

  const fpm_cfg_t cfg = {
    .uart_write_bytes = uart_write_bytes,
    .uart_read_bytes  = uart_read_bytes,
    .logging_func     = NULL,
    .sensor_cfg       = &sensor_cfg,
  };

  printf("Initializing...\n");
  fpm_RC_t rc = fpm_init(&cfg);
  if (rc != FPM_RC_OK)
  {
    print_err("Init", rc);
    serial_close();
    return 1;
  }

  int choice = -1;
  while (choice != 0)
  {
    fpm_set_led(FPM_LED_OFF);
    print_header(port);

    printf(ESC_BOLD "   [1]" ESC_RESET "  Test sensor communication\n");
    printf(ESC_BOLD "   [2]" ESC_RESET "  Add fingerprint\n");
    printf(ESC_BOLD "   [3]" ESC_RESET "  Add fingerprint with metadata\n");
    printf(ESC_BOLD "   [4]" ESC_RESET "  Scan fingerprint\n");
    printf(ESC_BOLD "   [5]" ESC_RESET "  Scan fingerprint + metadata\n");
    printf(ESC_BOLD "   [6]" ESC_RESET "  List all fingerprints\n");
    printf(ESC_BOLD "   [7]" ESC_RESET "  Edit fingerprint metadata\n");
    printf(ESC_BOLD "   [8]" ESC_RESET "  Delete fingerprint by ID\n");
    printf(ESC_BOLD "   [9]" ESC_RESET "  Delete all fingerprints\n");
    printf(ESC_BOLD "  [10]" ESC_RESET "  Delete by UUID\n");
    printf(ESC_BOLD "  [11]" ESC_RESET "  LED notification test\n");
    printf(ESC_BOLD "   [0]" ESC_RESET "  Exit\n");
    printf("\n" ESC_YELLOW ESC_BOLD "  > " ESC_RESET);

    if (scanf("%d", &choice) != 1)
    {
      wait_for_enter();
      choice = -1;
      continue;
    }
    wait_for_enter(); /* drain the trailing newline from scanf */

    switch (choice)
    {
    case 1:  run_test_communication();    break;
    case 2:  run_add_fingerprint();       break;
    case 3:  run_add_fingerprint_meta();  break;
    case 4:  run_scan_fingerprint();      break;
    case 5:  run_scan_fingerprint_meta(); break;
    case 6:  run_list_fingerprints();        break;
    case 7:  run_edit_fingerprint_meta();    break;
    case 8:  run_delete_fingerprint();    break;
    case 9:  run_delete_all();            break;
    case 10: run_delete_by_uuid();        break;
    case 11: run_led_test();              break;
    case 0:
      fpm_set_led(FPM_LED_OFF);
      printf("\n  " ESC_CYAN "Bye." ESC_RESET "\n\n");
      break;
    default:
      printf(ESC_RED "\n  Unknown option." ESC_RESET "\n");
      break;
    }

    if (choice != 0 && choice != 11 && choice != -1)
    {
      printf("\n" ESC_DIM "  Press Enter to return to menu..." ESC_RESET);
      wait_for_enter();
    }
  }

  serial_close();
  return 0;
}
