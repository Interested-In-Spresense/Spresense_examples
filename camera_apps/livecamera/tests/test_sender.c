#include <assert.h>
#include <errno.h>
#include <poll.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

ssize_t mock_write(int fd, const void *data, size_t size);
int mock_poll(struct pollfd *fds, nfds_t count, int timeout);

#define write mock_write
#define poll mock_poll
#include "frame_sender.inc"
#undef write
#undef poll

static uint8_t output[70012];
static size_t output_size;
static size_t max_write;
static int write_calls;
static int fail_call;
static int fail_errno;
static int poll_result;
static short poll_events;
static int poll_calls;

ssize_t mock_write(int fd, const void *data, size_t size)
{
  assert(fd == 7);
  write_calls++;
  if (write_calls == fail_call)
    {
      errno = fail_errno;
      return fail_errno == 0 ? 0 : -1;
    }

  if (size > max_write)
    {
      size = max_write;
    }

  assert(output_size + size <= sizeof(output));
  memcpy(output + output_size, data, size);
  output_size += size;
  return size;
}

int mock_poll(struct pollfd *fds, nfds_t count, int timeout)
{
  assert(count == 1 && fds[0].fd == 7 && timeout == 5000);
  assert(fds[0].events == POLLOUT);
  poll_calls++;
  fds[0].revents = poll_events;
  if (poll_result < 0)
    {
      errno = EINTR;
    }

  return poll_result;
}

static void reset(void)
{
  output_size = 0;
  max_write = sizeof(output);
  write_calls = 0;
  fail_call = -1;
  fail_errno = 0;
  poll_calls = 0;
  poll_result = 1;
  poll_events = POLLOUT;
}

int main(void)
{
  static uint8_t jpeg[70000];
  static const uint8_t header[] =
    { 'S', 'P', 'R', 'S', 0x00, 0x01, 0x11, 0x70 };
  size_t i;
  int failure;

  for (i = 0; i < sizeof(jpeg); i++)
    {
      jpeg[i] = i & 0xff;
    }

  reset();
  assert(send_jpeg(7, jpeg, sizeof(jpeg)) == 0);
  assert(output_size == sizeof(jpeg) + 12);
  assert(memcmp(output, header, 8) == 0);
  assert(memcmp(output + 8, jpeg, sizeof(jpeg)) == 0);
  assert(memcmp(output + 8 + sizeof(jpeg), "END\n", 4) == 0);

  reset();
  max_write = 1;
  assert(send_jpeg(7, jpeg, sizeof(jpeg)) == 0);
  assert(output_size == sizeof(jpeg) + 12);
  assert(memcmp(output, header, 8) == 0);
  assert(memcmp(output + 8, jpeg, sizeof(jpeg)) == 0);
  assert(memcmp(output + 8 + sizeof(jpeg), "END\n", 4) == 0);

  reset();
  fail_call = 1;
  fail_errno = EINTR;
  assert(send_jpeg(7, jpeg, 4) == 0);
  assert(output_size == 16);

  reset();
  fail_call = 2;
  fail_errno = EAGAIN;
  assert(send_jpeg(7, jpeg, 4) == 0);
  assert(poll_calls == 1 && output_size == 16);

  for (failure = 1; failure <= 3; failure++)
    {
      reset();
      fail_call = failure;
      fail_errno = EIO;
      assert(send_jpeg(7, jpeg, 4) == -1);
      assert(errno == EIO && write_calls == failure);
    }

  reset();
  fail_call = 1;
  assert(send_jpeg(7, jpeg, 4) == -1 && errno == EIO);

  reset();
  fail_call = 1;
  fail_errno = EAGAIN;
  poll_result = 0;
  assert(send_jpeg(7, jpeg, 4) == -1 && errno == ETIMEDOUT);

  reset();
  fail_call = 1;
  fail_errno = EAGAIN;
  poll_events = POLLHUP;
  assert(send_jpeg(7, jpeg, 4) == -1 && errno == EIO);

  reset();
  fail_call = 1;
  fail_errno = EAGAIN;
  poll_result = -1;
  assert(send_jpeg(7, jpeg, 4) == -1 && errno == EINTR);

  reset();
  assert(send_jpeg(7, jpeg, 0) == -1 && errno == EINVAL);
  assert(send_jpeg(7, NULL, 4) == -1 && errno == EINVAL);
#if SIZE_MAX > UINT32_MAX
  assert(send_jpeg(7, jpeg, (size_t)UINT32_MAX + 1) == -1 &&
         errno == EINVAL);
#endif
  assert(write_calls == 0);
  puts("JPEG serial protocol tests passed");
  return 0;
}
