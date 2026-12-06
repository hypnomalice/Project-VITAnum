#!/usr/bin/env python3
"""Generate Vita-optimized copies of libntrsystem gecom.c and sbc.c (OPT_CMDLIST_BORROW)."""
import argparse
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def transform_gecom(text: str) -> str:
    decl = "extern void Vitanum_HandleG3CommandsBorrowed(const void *ptr, unsigned int size);\n"
    flush_old = """        #ifdef SDK_PORT
        draw_msg_t msg = {};
        msg.type = DRAW_CMD_G3_CMD_LIST;
        u8 * cmdBuf = malloc( (NNS_G3dGeBuffer->idx << 2) );
        memcpy(cmdBuf, NNS_G3dGeBuffer->data, NNS_G3dGeBuffer->idx << 2);
        msg.data.ptr = cmdBuf;
        msg.size = (NNS_G3dGeBuffer->idx << 2);
        // cmdBuf is freed by the command handler
        SIM_HandleG3Command( &msg );
        #else"""
    flush_new = """        #ifdef SDK_PORT
        Vitanum_HandleG3CommandsBorrowed(NNS_G3dGeBuffer->data, NNS_G3dGeBuffer->idx << 2);
        NNS_G3dGeBuffer->idx = 0;
        #else"""
    if text.count(flush_old) != 1:
        raise ValueError("Review gecom.c NNS_G3dGeFlushBuffer boundary")
    text = text.replace(flush_old, flush_new)

    op_old = """    #ifdef SDK_PORT
    draw_msg_t msg = {};
    msg.type = DRAW_CMD_G3_CMD_LIST;
    u8 * cmdBuf = malloc( (sizeof(u8) * num << 2) + sizeof(u32) );
    *(u32*)cmdBuf = op;
    memcpy(cmdBuf+4, args, num << 2);
    msg.data.ptr = cmdBuf;
    msg.size = (num << 2) + 4;
    // cmdBuf is freed by the command handler
    SIM_HandleG3Command( &msg );
    #else"""
    op_new = """    #ifdef SDK_PORT
    {
        u32 bytes = (num << 2) + 4;
        if (num < 63) {
            u32 stackBuf[64];
            stackBuf[0] = op;
            if (num) memcpy(stackBuf + 1, args, num << 2);
            Vitanum_HandleG3CommandsBorrowed(stackBuf, bytes);
        } else {
            draw_msg_t msg = {};
            msg.type = DRAW_CMD_G3_CMD_LIST;
            u8 *cmdBuf = malloc(bytes);
            *(u32 *)cmdBuf = op;
            memcpy(cmdBuf + 4, args, num << 2);
            msg.data.ptr = cmdBuf;
            msg.size = bytes;
            SIM_HandleG3Command(&msg);
        }
    }
    #else"""
    if text.count(op_old) != 1:
        raise ValueError("Review gecom.c NNS_G3dGeBufferOP_N boundary")
    text = decl + text.replace(op_old, op_new)
    return text


def transform_sbc(text: str) -> str:
    decl = (
        "#define FX_Mul(v1, v2) FX_MulInline(v1, v2)\n"
        "#define FX_Mul32x64c(v32, v64c) FX_Mul32x64cInline(v32, v64c)\n"
        "extern void Vitanum_HandleG3CommandsBorrowed(const void *ptr, unsigned int size);\n"
    )
    bb1_old = """            draw_msg_t msg = {};
            msg.type = DRAW_CMD_G3_CMD_LIST;
            u8 * cmdBuf = malloc(sizeof(MtxFx43) + sizeof(VecFx32) + sizeof(u32) );
            *(u32*)cmdBuf = GX_PACK_OP(G3OP_MTX_POP, G3OP_MTX_MODE, G3OP_MTX_LOAD_4x3, G3OP_NOP);
            memcpy(cmdBuf+4, &bbcmd1[3], sizeof(MtxFx43) + sizeof(VecFx32));
            msg.data.ptr = cmdBuf;
            msg.size = (sizeof(MtxFx43) + sizeof(VecFx32) + sizeof(u32));
            SIM_HandleG3Command( &msg );"""
    bb1_new = """            {
                u32 stackBuf[(sizeof(MtxFx43) + sizeof(VecFx32) + sizeof(u32)) / 4];
                stackBuf[0] = GX_PACK_OP(G3OP_MTX_POP, G3OP_MTX_MODE, G3OP_MTX_LOAD_4x3, G3OP_NOP);
                memcpy(stackBuf + 1, &bbcmd1[3], sizeof(MtxFx43) + sizeof(VecFx32));
                Vitanum_HandleG3CommandsBorrowed(stackBuf, sizeof(stackBuf));
            }"""
    if text.count(bb1_old) != 1:
        raise ValueError("Review sbc.c billboard site 1 boundary")
    text = text.replace(bb1_old, bb1_new)

    bb2_old = """            #ifdef SDK_PORT
            draw_msg_t msg = {};
            msg.type = DRAW_CMD_G3_CMD_LIST;
            u8 * cmdBuf = malloc( 18 * sizeof(u32) );
            memcpy(cmdBuf, bbcmd1, 18 * sizeof(u32));
            msg.data.ptr = cmdBuf;
            msg.size = (18 * sizeof(u32));
            SIM_HandleG3Command( &msg );
            #else"""
    bb2_new = """            #ifdef SDK_PORT
            Vitanum_HandleG3CommandsBorrowed(bbcmd1, 18 * sizeof(u32));
            #else"""
    if text.count(bb2_old) != 1:
        raise ValueError("Review sbc.c billboard site 2 boundary")
    text = decl + text.replace(bb2_old, bb2_new)
    return text


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output_dir", type=Path)
    args = parser.parse_args()
    g3d_src = ROOT / "engine/subprojects/libntrsystem/libraries/g3d/src"
    args.output_dir.mkdir(parents=True, exist_ok=True)
    for name, fn in (("gecom.c", transform_gecom), ("sbc.c", transform_sbc)):
        src_text = (g3d_src / name).read_text().replace("\r\n", "\n")
        out_text = fn(src_text)
        out_path = args.output_dir / name
        if not out_path.is_file() or out_path.read_text() != out_text:
            out_path.write_text(out_text)


if __name__ == "__main__":
    main()
