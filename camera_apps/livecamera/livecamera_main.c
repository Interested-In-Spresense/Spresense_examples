/*
 * livecamera_main.c - Spresense JPEG camera over USB CDC
 *
 * Captures JPEG images from ISX019 camera and sends them via USB CDC
 * in a simple frame protocol: "SPRS" + size (4 bytes) + JPEG + "END\n"
 *
 * Camera and USB CDC flow adapted from NuttX examples:
 * apps/examples/camera/camera_main.c
 * apps/examples/usbserial/usbserial_main.c
 *
 * Author: Interested-In-Spresense
 * Copyright (c) 2026
 *
 * Licensed to the Apache Software Foundation (ASF) under one or more
 * contributor license agreements. See the NOTICE file distributed with
 * this work for additional information regarding copyright ownership.
 * The ASF licenses this file to you under the Apache License, Version 2.0
 * (the "License"); you may not use this file except in compliance with
 * the License. You may obtain a copy of the License at
 *
 *   http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */
#include <nuttx/config.h>

#include <sys/boardctl.h>
#include <sys/ioctl.h>
#include <nuttx/usb/cdc.h>
#include <nuttx/usb/cdcacm.h>
#include <nuttx/usb/usbdev.h>
#include <nuttx/video/video.h>

#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <sched.h>
#include <signal.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <termios.h>
#include <unistd.h>

#define VIDEO_DEVICE "/dev/video"
#define USB_DEVICE   "/dev/ttyACM0"
#define JPEG_WIDTH   1280
#define JPEG_HEIGHT  720
#define JPEG_BUFSIZE (512 * 1024)

static int write_all(int fd, const uint8_t *data, size_t size)
{
  while (size > 0)
    {
      ssize_t written = write(fd, data, size);
      if (written > 0)
        {
          data += written;
          size -= written;
        }
      else if (written == 0)
        {
          errno = EIO;
          return -1;
        }
      else if (errno == EAGAIN || errno == EWOULDBLOCK)
        {
          struct pollfd pfd = { .fd = fd, .events = POLLOUT };
          int ret = poll(&pfd, 1, 5000);
          if (ret <= 0)
            {
              if (ret == 0)
                {
                  errno = ETIMEDOUT;
                }

              return -1;
            }

          if (pfd.revents & (POLLERR | POLLHUP | POLLNVAL))
            {
              errno = EIO;
              return -1;
            }
        }
      else if (errno != EINTR)
        {
          return -1;
        }
    }

  return 0;
}

static int send_jpeg(int fd, const uint8_t *jpeg, size_t size)
{
  uint8_t header[8] =
  {
    'S', 'P', 'R', 'S',
    (uint8_t)(size >> 24), (uint8_t)(size >> 16),
    (uint8_t)(size >> 8), (uint8_t)size
  };
  static const uint8_t trailer[] = { 'E', 'N', 'D', '\n' };

  if (jpeg == NULL || size == 0 || size > UINT32_MAX)
    {
      errno = EINVAL;
      return -1;
    }

  if (write_all(fd, header, sizeof(header)) < 0 ||
      write_all(fd, jpeg, size) < 0 ||
      write_all(fd, trailer, sizeof(trailer)) < 0)
    {
      return -1;
    }

  return 0;
}

static volatile sig_atomic_t g_stop;

static void stop_capture(int signo)
{
  (void)signo;
  g_stop = 1;
}

/* camera example: S_FMT -> REQBUFS -> QBUF -> STREAMON. */

static int camera_prepare(int fd, void *memory)
{
  struct v4l2_format fmt = { 0 };
  struct v4l2_requestbuffers req = { 0 };
  struct v4l2_buffer buf = { 0 };
  struct v4l2_ext_control wb = { 0 };
  struct v4l2_ext_controls ctrls = { 0 };
  enum v4l2_buf_type type = V4L2_BUF_TYPE_STILL_CAPTURE;

  fmt.type = type;
  fmt.fmt.pix.width = JPEG_WIDTH;
  fmt.fmt.pix.height = JPEG_HEIGHT;
  fmt.fmt.pix.field = V4L2_FIELD_ANY;
  fmt.fmt.pix.pixelformat = V4L2_PIX_FMT_JPEG;
  if (ioctl(fd, VIDIOC_S_FMT, (uintptr_t)&fmt) < 0)
    {
      return -1;
    }

  wb.id = V4L2_CID_AUTO_N_PRESET_WHITE_BALANCE;
  wb.value = V4L2_WHITE_BALANCE_DAYLIGHT;
  ctrls.ctrl_class = V4L2_CTRL_CLASS_CAMERA;
  ctrls.count = 1;
  ctrls.controls = &wb;
  if (ioctl(fd, VIDIOC_S_EXT_CTRLS, (uintptr_t)&ctrls) < 0)
    {
      return -1;
    }

  req.type = type;
  req.memory = V4L2_MEMORY_USERPTR;
  req.count = 1;
  req.mode = V4L2_BUF_MODE_FIFO;
  if (ioctl(fd, VIDIOC_REQBUFS, (uintptr_t)&req) < 0)
    {
      return -1;
    }

  buf.type = type;
  buf.memory = V4L2_MEMORY_USERPTR;
  buf.index = 0;
  buf.m.userptr = (uintptr_t)memory;
  buf.length = JPEG_BUFSIZE;
  if (ioctl(fd, VIDIOC_QBUF, (uintptr_t)&buf) < 0 ||
      ioctl(fd, VIDIOC_STREAMON, (uintptr_t)&type) < 0)
    {
      return -1;
    }

  return 0;
}

static int get_camimage(int fd, struct v4l2_buffer *buf)
{
  memset(buf, 0, sizeof(*buf));
  buf->type = V4L2_BUF_TYPE_STILL_CAPTURE;
  buf->memory = V4L2_MEMORY_USERPTR;
  return ioctl(fd, VIDIOC_DQBUF, (uintptr_t)buf);
}

static int release_camimage(int fd, struct v4l2_buffer *buf)
{
  return ioctl(fd, VIDIOC_QBUF, (uintptr_t)buf);
}

/* usbserial example: register CDC ACM, then retry open on ENOTCONN. */

static int usbserial_connect(void **handle)
{
  struct boardioc_usbdev_ctrl_s usb = { 0 };
  int fd;

  usb.usbdev = BOARDIOC_USBDEV_CDCACM;
  usb.action = BOARDIOC_USBDEV_CONNECT;
  usb.instance = 0;
  usb.handle = handle;
  if (boardctl(BOARDIOC_USBDEV_CONTROL, (uintptr_t)&usb) < 0)
    {
      return -1;
    }

  printf("livecamera: connect extension-board USB, then open the PC viewer\n");
  while (!g_stop)
    {
      fd = open(USB_DEVICE, O_RDWR | O_NONBLOCK);
      if (fd >= 0)
        {
          return fd;
        }

      if (errno != ENOTCONN)
        {
          return -1;
        }

      sleep(1);
    }

  errno = EINTR;
  return -1;
}

static int usbserial_prepare(int fd)
{
  struct termios term;
  int control_lines;

  if (tcgetattr(fd, &term) < 0)
    {
      return -1;
    }

  cfmakeraw(&term);
  if (cfsetispeed(&term, B921600) < 0 ||
      cfsetospeed(&term, B921600) < 0 ||
      tcsetattr(fd, TCSANOW, &term) < 0)
    {
      return -1;
    }

  while (!g_stop)
    {
      if (ioctl(fd, CAIOC_GETCTRLLINE, (uintptr_t)&control_lines) < 0)
        {
          return -1;
        }

      if ((control_lines & CDCACM_UART_DTR) != 0)
        {
          return 0;
        }

      usleep(100000);
    }

  errno = EINTR;
  return -1;
}

int main(int argc, FAR char *argv[])
{
  struct boardioc_usbdev_ctrl_s usb = { 0 };
  struct sigaction action = { 0 };
  struct sigaction previous;
  struct v4l2_buffer buf;
  void *usb_handle = NULL;
  void *memory = NULL;
  unsigned long limit = 0;
  unsigned long frames = 0;
  bool video_ready = false;
  bool streaming = false;
  int camera_fd = -1;
  int serial_fd = -1;
  int ret;
  int result = EXIT_FAILURE;
  const char *operation = "initialization";

  if (argc > 2)
    {
      fprintf(stderr, "Usage: livecamera [frame-count (0 = unlimited)]\n");
      return EXIT_FAILURE;
    }

  if (argc == 2)
    {
      char *end;

      errno = 0;
      limit = strtoul(argv[1], &end, 10);
      if (errno != 0 || argv[1][0] < '0' || argv[1][0] > '9' ||
          *end != '\0')
        {
          fprintf(stderr, "livecamera: invalid frame count: %s\n", argv[1]);
          return EXIT_FAILURE;
        }
    }

  g_stop = 0;
  action.sa_handler = stop_capture;
  sigemptyset(&action.sa_mask);
  if (sigaction(SIGINT, &action, &previous) < 0)
    {
      perror("livecamera: sigaction");
      return EXIT_FAILURE;
    }

  operation = "register/open USB CDC";
  serial_fd = usbserial_connect(&usb_handle);
  if (serial_fd < 0)
    {
      if (errno == EINTR && g_stop)
        {
          result = EXIT_SUCCESS;
          goto cleanup;
        }

      goto fail;
    }

  operation = "configure USB raw mode / wait for PC viewer (DTR)";
  if (usbserial_prepare(serial_fd) < 0)
    {
      if (errno == EINTR && g_stop)
        {
          result = EXIT_SUCCESS;
          goto cleanup;
        }

      goto fail;
    }

  operation = "video_initialize";
  ret = video_initialize(VIDEO_DEVICE);
  if (ret < 0)
    {
      errno = -ret;
      goto fail;
    }

  video_ready = true;
  operation = "open camera";
  camera_fd = open(VIDEO_DEVICE, O_RDWR | O_NONBLOCK);
  if (camera_fd < 0)
    {
      goto fail;
    }

  operation = "allocate JPEG buffer";
  memory = memalign(32, JPEG_BUFSIZE);
  if (memory == NULL)
    {
      errno = ENOMEM;
      goto fail;
    }

  operation = "configure HD JPEG camera";
  if (camera_prepare(camera_fd, memory) < 0)
    {
      goto fail;
    }

  /* camera example: zero requests continuous still capture. */

  operation = "start still capture";
  if (ioctl(camera_fd, VIDIOC_TAKEPICT_START, 0) < 0)
    {
      goto fail;
    }

  streaming = true;
  printf("livecamera: streaming %dx%d JPEG; Ctrl-C to stop\n",
         JPEG_WIDTH, JPEG_HEIGHT);
  while (!g_stop && (limit == 0 || frames < limit))
    {
      operation = "dequeue JPEG";
      if (get_camimage(camera_fd, &buf) < 0)
        {
          /* This SDK's blocking DQBUF ignores signals. */

          if (errno == EAGAIN)
            {
              usleep(10000);
              continue;
            }

          if (errno == EINTR && g_stop)
            {
              break;
            }

          goto fail;
        }

      operation = "captured JPEG (overflow or invalid frame)";
      if ((buf.flags & V4L2_BUF_FLAG_ERROR) != 0 ||
          buf.bytesused < 4 || buf.bytesused > JPEG_BUFSIZE ||
          buf.m.userptr != (uintptr_t)memory ||
          ((uint8_t *)memory)[0] != 0xff ||
          ((uint8_t *)memory)[1] != 0xd8)
        {
          errno = EIO;
          goto fail;
        }

      operation = "send JPEG over USB";
      if (send_jpeg(serial_fd, memory, buf.bytesused) < 0)
        {
          if (errno == EINTR && g_stop)
            {
              break;
            }

          goto fail;
        }

      frames++;
      operation = "requeue JPEG buffer";
      if (release_camimage(camera_fd, &buf) < 0)
        {
          goto fail;
        }
    }

  /* Nonblocking close does not drain the serial driver's pending bytes. */

  operation = "drain final USB frame";
  if (!g_stop && tcdrain(serial_fd) < 0)
    {
      goto fail;
    }

  result = EXIT_SUCCESS;
  goto cleanup;

fail:
  fprintf(stderr, "livecamera: %s: %s (%d)\n",
          operation, strerror(errno), errno);

cleanup:
  if (streaming &&
      ioctl(camera_fd, VIDIOC_TAKEPICT_STOP, 0) < 0)
    {
      perror("livecamera: stop capture");
      result = EXIT_FAILURE;
    }

  /* Closing the video device stops DMA before its user buffer is freed. */

  if (camera_fd >= 0 && close(camera_fd) < 0)
    {
      perror("livecamera: close camera");
      result = EXIT_FAILURE;
    }

  free(memory);
  if (video_ready)
    {
      ret = video_uninitialize(VIDEO_DEVICE);
      if (ret < 0)
        {
          fprintf(stderr, "livecamera: video_uninitialize: %s (%d)\n",
                  strerror(-ret), -ret);
          result = EXIT_FAILURE;
        }
    }

  if (serial_fd >= 0 && close(serial_fd) < 0)
    {
      perror("livecamera: close USB");
      result = EXIT_FAILURE;
    }

  if (usb_handle != NULL)
    {
      usb.usbdev = BOARDIOC_USBDEV_CDCACM;
      usb.action = BOARDIOC_USBDEV_DISCONNECT;
      usb.instance = 0;
      usb.handle = &usb_handle;
      if (boardctl(BOARDIOC_USBDEV_CONTROL, (uintptr_t)&usb) < 0)
        {
          perror("livecamera: unregister USB");
          result = EXIT_FAILURE;
        }
    }

  if (sigaction(SIGINT, &previous, NULL) < 0)
    {
      perror("livecamera: restore SIGINT");
      result = EXIT_FAILURE;
    }

  printf("livecamera: stopped after %lu frame(s)\n", frames);
  return result;
}

#ifdef CONFIG_CAMERA_APPS_LIVECAMERA_AUTOSTART
int nsh_main(int argc, char *argv[]);

/* Override the board's weak entry point while retaining its NSH console. */

int spresense_main(int argc, char *argv[])
{
  int pid = task_create("livecamera",
                        CONFIG_CAMERA_APPS_LIVECAMERA_PRIORITY,
                        CONFIG_CAMERA_APPS_LIVECAMERA_STACKSIZE,
                        main, NULL);
  if (pid < 0)
    {
      perror("livecamera: autostart");
      return EXIT_FAILURE;
    }

  printf("livecamera: autostarted as PID %d\n", pid);
  return nsh_main(argc, argv);
}
#endif
