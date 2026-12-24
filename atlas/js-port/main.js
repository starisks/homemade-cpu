console.log("hello")

const fs = require("node:fs");
const path = require("node:path")

// registers
let reg = Object.fromEntries([...'abcdefghijklmnopqrstuvwxyz{|}~()'].map(c => [c, 0]));
const reg_codes = Object.fromEntries([...'abcdefghijklmnopqrstuvwxyz{|}~()'].map((c, i) => [c, i]));

// mem
let memory = new Uint32Array(256);
let instruction_memory = []
let mask = 0xFFFFFFFF

// instruction set
let isa = {
    "add" : 0x00,
    "sub" : 0x01,
    "load" : 0x02,
    "halt" : 0x04,
    "and" : 0x05,
    "or" : 0x06,
    "xor" : 0x07,
    "not" : 0x08,
    "<<" : 0x09,
    ">>" : 0x10,
    "clr" : 0x12,
    "inc" : 0x13,
    "dec" : 0x14,
    "nop" : 0x15,
    "loadi" : 0x16,
    "addi" : 0x17,
    "subi" : 0x18,
    "jmp" : 0x19,
    "loop" : 0x20,
    "rol" : 0x21,
    "ror" : 0x22,
    "call" : 0x23,
    "ret" : 0x24,
    "branch" : 0x25,
    "uml" : 0x26,
    "udv" : 0x27,
    "sml" : 0x28,
    "sdv" : 0x29,
    "neg" : 0x30,
    "andi" : 0x31,
    "andn" : 0x32,
    "ori" : 0x33,
    "xori" : 0x34,
    "orn" : 0x35,
    "xnor" : 0x36,
    "sh1add" : 0x37,
    "sh2add" : 0x38,
    "sh3add" : 0x39,
    "rem" : 0x40,
    "remi" : 0x41,
}

// signed integer
function signed32(x) {
    return x | 0;
}

// alu
function alu(x, y, operation) {
    if (operation == "add" || operation == "addi") {
        return (x + y) & mask
    }
    else if (operation == "sub" || operation == "subi") {
        return (x - y) & mask
    }
    else if (operation == "and" || operation == "andi" || operation == "andn") {
        return (x & y)
    }
    else if (operation == "or" || operation == "ori" || operation == "orn") {
        return (x | y)
    }
    else if (operation == "xor" || operation == "xori" || operation == "xnor") {
        return (x ^ y)
    }
    else if (operation == "not") {
        return (~x) & mask
    }
    else if (operation == "<<") {
        return (x << y) & mask
    }
    else if (operation == ">>") {
        return (x >> y)
    }
    else if (operation == "rol") {
        y %= 32
        return ((x << y) | (x >>> (32 - y))) & mask
    }
    else if (operation == "ror") {
        y %= 32
        return ((x >>> y) | (x << (32 - y))) & mask
    }
    else if (operation == "uml") {
        return (x * y) & mask
    }
    else if (operation == "udv") {
        if (y == 0) {
            throw "Zero Division Error"
        }
        return Math.trunc(x / y) & mask
    }
    else if (operation == "sml") {
        x = signed32(x)
        y = signed32(y)
        return (x * y) & mask
    }
    else if (operation === "sdv") {
        x = signed32(x)
        y = signed32(y)
        if (y == 0) {
            throw "Zero Division Error"
        }
        return Math.trunc(x / y) & mask
    }
    else if (operation == "max") {
        return Math.max(x, y)
    }
    else if (operation == "min") {
        return Math.min(x, y)
    }
    else if (operation == "cmp") {
        return (x == y)
    }
    else if (operation == "rem") {
        return (x % y)
    } else {
        throw "Invalid Operation : " + operation
    }
}

// dreaded encode
function encode(instruction, ...operands) {
    if (!Object.hasOwn(isa, instruction)) {
        throw "invalid instruction" + instruction
    }
    let opcode = isa[instruction]
    let encoded_operands = []

    for (const operand of operands) {
        if (typeof operand === "string" && Object.hasOwn(reg_codes, operand)) {
            encoded_operands.push(["reg", reg_codes[operand]])
        }
        else if (Number.isInteger(operand)) {
            if (operand < 0 || operand > mask) {
                throw "invalid address" + operand
            }
            encoded_operands.push(["imm", operand])
        } else {
            throw "invalid operand" + operand
        }
    }
    return [opcode, encoded_operands]
}

// lstrip
function ltrim(x, characters) {
    var start = 0;
    while (characters.indexOf(x[start]) >= 0) {
        start += 1;
    }
    return x.substr(start);
}

// hex comprehension
function parse_operand(x) {
    let body;

    x = x.toLowerCase();
    body = ltrim(x, "+-")
    
    let value = Number(x)
    
    if (!Number.isInteger(value) || value < -2147483648 || value > 4294967295) {
        throw "imm out of range" + value
    }

    return value & mask
}

// parsing assembly
function parse_asm_operand(x) {
    x = x.toLowerCase()

    if (Object.hasOwn(reg_codes, x)) {
        return x;
    }

    return parse_operand(x)
}

// code
const source = fs.readFileSync("~/Desktop/Voxl_ie286/atlas/program.asm", "utf-8")

for (let line of source.split(/\r?\n/)) {
    line = line.split("#")[0].split(";")[0]
    let parts = line.replaceAll(",", " ").trim().split(/\s+/);

    if (parts[0]) {
        const [instruction, ...operands] = parts;

        instruction_memory.push(encode(instruction, ...operands.map(parse_asm_operand)))
    }
}

// decode
function decode(instruction) {
    const [opcode, operands] = instruction
    let operation = null;

    for (const [name, code] of Object.entries(isa)) {
        if (code === opcode) {
            operation = name
            break
        }
    }
    let decoded_operands = []
    for (const [operand_type, value] of operands) {
        if (operand_type === "reg") {
            let reg_names = Object.keys(reg_codes)
            decoded_operands.push(reg_names[value])
        }
        else if (operand_type === "imm") {
            decoded_operands.push(value)
        }
    }
    return [operation, decoded_operands]
}

// read instruction
function read_instruction(address) {
    return instruction_memory[address]
}

// instruction variables
const diops = ["add","sub","and","or","xor","<<",">>","rol","ror","uml","udv","sml","sdv", "rem"];
const imm_diops = ["addi","subi","andi","ori","xori","remi"];
const notop = ["andn", "orn", "xnor"];
const shop = ["sh1add", "sh2add", "sh3add"];

// most classic CPU
class CPU {
    constructor() {
        this.pc = 0
        this.ir = null
        this.halted = false
        this.zero_flag = false
        this.stack = []
    }
    execute(operation, operands) {
        if (diops.contains(operation)) {
            let [dest, src] = operands;

            reg[dest] = alu(
                reg[dest],
                reg[src],
                operation
            )

            this.zero_flag = (reg[dest] == 0);
        } else if (imm_diops.contains(operation)) {
            let [dest, value] = operands;

            reg[dest] = alu(
                reg[dest],
                value,
                operation
            )

            this.zero_flag = (reg[dest] == 0)
        } else if (notop.contains(operation)) {
            let [dest, src, src2] = operands

            reg[dest] = alu(
                reg[src],
                (~(reg[src2])) & mask,
                operation
            )

            this.zero_flag = (reg[dest] == 0)
        } else if (shop.contains(operation)) {
            let [dest, src, src2] = operands

            reg[dest] = ((reg[src] << Number(operation[3])) + src2) & mask

            this.zero_flag = (reg[dest] == 0)
        } else if (operation == "clr") {
            let [dest] = operands

            reg[dest] = 0

            this.zero_flag = (reg[dest] == 0)
        } else if (operation == "inc") {
            let [dest] = operands

            reg[dest] += 1

            this.zero_flag = (reg[dest] == 0)
        } else if (operation == "dec") {
            let [dest] = operands;

            reg[dest] -= 1

            this.zero_flag = (reg[dest] == 0)
        } else if (operation == "nop") {
            ;
        } else if (operation == "neg") {
            let [dest] = operands

            reg[dest] = (-reg[dest])

            this.zero_flag = (reg[dest] == 0)
        } else if (operation == "branch") {
            let [address] = operands

            if (this.zero_flag) {
                return ["jump", address]
            }
        } else if (operation == "jmp") {
            let [address] = operands;

            return ["jump", address]
        } else if (operation == "not") {
            let [dest] = operands

            reg[dest] = alu(
                reg[dest],
                0,
                "not"
            )

            this.zero_flag = (reg[dest] == 0)
        } else if (operation == "load") {
            let [dest, src] = operands

            reg[dest] = reg[src]

            this.zero_flag = (reg[dest] == 0)
        } else if (operation == "loadi") {
            let [dest, value] = operands

            reg[dest] = value

            this.zero_flag = (reg[dest] == 0)
        } else if (operation == "loop") {
            let [dest, address] = operands

            reg[dest] = (reg[dest] - 1) & mask

            if (reg[dest] != 0) {
                return ["loop", address]
            }
        } else if (operation == "call") {
            let [address] = operands

            this.stack.push(this.pc + 1)

            return ["jump", address]
        } else if (operation == "ret") {
            if (this.stack.lenght == 0) {
                throw "stack is empty"
            }

            let return_address = this.stack.pop()

            return ['jump', return_address]
        } else if (operation == "halt") {
            return "halted"
        }
        return false
    }
    fetch() {
        this.ir = read_instruction(this.pc)
    }
    step() {
        if (this.halted) {
            return
        }
        if (this.pc < 0 || this.pc >= instruction_memory.length) {
            this.halted = true
            return
        }
        this.fetch()
        const [operation, operands] = decode(this.ir)
        let result = this.execute(operation, operands)

        if (result === "halted") {
            this.halted = true
        }
        else if (Array.isArray(result)) {
            const [kind, target] = result

            if (target < 0 || target >= instruction_memory.length) {
                throw (kind + "is invalid" + target)
            }
            this.pc = target
        } else {
            this.pc = this.pc + 1
        }
    }
    run(max_steps = 1000000) {
        for (let _ = 0; _ < max_steps; _++) {
            this.step()
            if (this.halted === true) {
                return
            } 
        }
        throw "maximum steps reached"
    }
}

// instancing cpu
const cpu = new CPU()

// running cpu
cpu.run()

// register dump
console.log("register dump: \n")

for (const [name, value] of Object.entries(reg)) {
    console.log(`${name}:${value}`)
}