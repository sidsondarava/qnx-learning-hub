#include <iostream>
#include <cstdlib>
#include <cstring>
#include <unistd.h>
#include <errno.h>
#include <sys/iofunc.h>
#include <sys/dispatch.h>

static iofunc_attr_t        g_attr;
static resmgr_connect_funcs_t g_connect_funcs;
static resmgr_io_funcs_t      g_io_funcs;

// Global buffer to store data written to our device
static char g_device_buffer[256] = "Default initial hardware state\n";
static size_t g_data_length = std::strlen(g_device_buffer);

// Custom READ Handler
int my_io_read(resmgr_context_t *ctp, io_read_t *msg, RESMGR_OCB_T *ocb) {
    int status = iofunc_read_verify(ctp, msg, ocb, nullptr);
    if (status != EOK) return status;

    if ((msg->i.xtype & _IO_XTYPE_MASK) != _IO_XTYPE_NONE) return ENOSYS;

    size_t bytes_left = (ocb->offset < g_data_length) ? (g_data_length - ocb->offset) : 0;
    size_t nbytes = std::min((size_t)msg->i.nbytes, bytes_left);

    if (nbytes > 0) {
        MsgReply(ctp->rcvid, nbytes, g_device_buffer + ocb->offset, nbytes);
        ocb->offset += nbytes;
    } else {
        MsgReply(ctp->rcvid, 0, nullptr, 0); // EOF
    }

    return _RESMGR_NOREPLY;
}

// Custom WRITE Handler
int my_io_write(resmgr_context_t *ctp, io_write_t *msg, RESMGR_OCB_T *ocb) {
    // 1. Verify client opened fd with write permissions
    int status = iofunc_write_verify(ctp, msg, ocb, nullptr);
    if (status != EOK) return status;

    if ((msg->i.xtype & _IO_XTYPE_MASK) != _IO_XTYPE_NONE) return ENOSYS;

    size_t nbytes = msg->i.nbytes;
    if (nbytes >= sizeof(g_device_buffer)) {
        nbytes = sizeof(g_device_buffer) - 1; // Prevent buffer overflow
    }

    // 2. Extract incoming data from client message payload
    // ctp->msg contains header (_IO_WRITE msg) followed by data bytes
    char* incoming_data = (char*)(msg + 1); 

    // 3. Store incoming data into our device memory/buffer
    std::memcpy(g_device_buffer, incoming_data, nbytes);
    g_device_buffer[nbytes] = '\0'; // Null-terminate string
    g_data_length = nbytes;

    // Reset offset so subsequent reads start from beginning of new data
    ocb->offset = 0; 

    std::cout << "[ResMgr] Hardware updated with " << nbytes << " bytes: " << g_device_buffer;

    // 4. Reply to client returning number of bytes successfully written
    _IO_SET_WRITE_NBYTES(ctp, nbytes);
    
    // Update attribute modification timestamps
    g_attr.flags |= IOFUNC_ATTR_MTIME | IOFUNC_ATTR_CTIME;

    return _RESMGR_DEFAULT; // Tells dispatch layer to reply using _IO_SET_WRITE_NBYTES
}

int main() {
    dispatch_t* dpp = dispatch_create();
    if (!dpp) return EXIT_FAILURE;

    resmgr_attr_t resmgr_attr;
    std::memset(&resmgr_attr, 0, sizeof(resmgr_attr));
    resmgr_attr.nparts_max = 1;
    resmgr_attr.msg_max_size = 2048;

    iofunc_func_init(_RESMGR_CONNECT_NFUNCS, &g_connect_funcs,
                     _RESMGR_IO_NFUNCS, &g_io_funcs);

    // Attach custom read and write handlers
    g_io_funcs.read  = my_io_read;
    g_io_funcs.write = my_io_write;

    iofunc_attr_init(&g_attr, S_IFCHR | 0666, nullptr, nullptr);

    int resmgr_id = resmgr_attach(dpp, &resmgr_attr, "/dev/myresmgr",
                                  _FTYPE_ANY, 0,
                                  &g_connect_funcs, &g_io_funcs,
                                  &g_attr);

    if (resmgr_id == -1) return EXIT_FAILURE;

    resmgr_context_t* ctp = resmgr_context_alloc(dpp);
    std::cout << "[ResMgr] Listening on /dev/myresmgr...\n";

    while (true) {
        ctp = dispatch_block(ctp);
        if (!ctp) break;
        dispatch_handler(ctp);
    }

    return EXIT_SUCCESS;
}