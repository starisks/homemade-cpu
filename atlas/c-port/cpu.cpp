#include <iostream>
#include <unordered_map>
#include <string>
#include <array>
#include <cstdint>
#include <vector>
#include <stdexcept>
#include <fstream>
#include <stdexcept>
#include <sstream>
#include <algorithm>
#include <stack>

// misc variables
constexpr std::uint32_t mask = 0xFFFFFFFFu;

// something ig
enum class OperandType {
    REGISTER, 
    IMMEDIATE,
    INT
};

struct EncodedOperand {
    std::string type;
    std::uint32_t value;
};

struct Operand {
    OperandType type;
    std::string value;

    Operand(OperandType type, std::string value)
        : type(type), value(value) {}
};

struct Instruction {
    int opcode;
    std::vector<EncodedOperand> operands;
};

struct DecodedOperand {
    std::string operation;
    std::vector<std::string> operands;
};

enum class ResultType {
    BOOL,
    STRING,
    TUPLE,
    ENCODED
};

struct ExecuteResult {
    ResultType type;
    bool bool_value;
    std::string string_value;
    std::vector<int> tuple_value;
    std::string kind;
    int target;
};

std::array<std::uint32_t, 32> reg{};

std::array<std::string, 32> reg_names = [] {
    std::array<std::string, 32> names;
    for (int i = 0; i < 32; i++) {
        names[i] = std::string(1, 'a' + i);
    }
    return names;
}();

std::unordered_map<std::string, int> reg_codes = [] {
    std::unordered_map<std::string, int> codes;

    for (int i = 0; i < 32; i++) {
        codes[std::string(1, 'a' + i)] = i;
    }
    return codes;
}();

// mem
std::array<uint32_t, 256> memory{};
std::vector<Instruction> instruction_memory;


// instruction set
std::unordered_map<std::string, int> isa = {
    {"add" , 0x00},
    {"sub" , 0x01},
    {"load" , 0x02},
    {"and" , 0x05},
    {"halt" , 0x04},
    {"or" , 0x06},
    {"xor" , 0x07},
    {"not" , 0x08},
    {"<<" , 0x09},
    {">>" , 0x10},
    {"mov" , 0x11},
    {"clr" , 0x12},
    {"inc" , 0x13},
    {"dec" , 0x14},
    {"nop" , 0x15},
    {"loadi" , 0x16},
    {"addi" , 0x17},
    {"subi" , 0x18},
    {"jmp" , 0x19},
    {"loop" , 0x20},
    {"rol" , 0x21},
    {"ror" , 0x22},
    {"call" , 0x23},
    {"ret" , 0x24},
    {"branch" , 0x25},
    {"uml" , 0x26},
    {"udv" , 0x27},
    {"sml" , 0x28},
    {"sdv" , 0x29},
    {"neg" , 0x30},
    {"andi" , 0x31},
    {"andn" , 0x32},
    {"ori" , 0x33},
    {"xori" , 0x34},
    {"orn" , 0x35},
    {"xnor" , 0x36},
    {"sh1add" , 0x37},
    {"sh2add" , 0x38},
    {"sh3add" , 0x39},
    {"rem" , 0x40},
    {"remi" , 0x41}
};

std::int32_t signed32(std::uint32_t x) {
    if (x & 0x80000000u) {
        return static_cast<std::int32_t>(
            static_cast<std::int64_t>(x) - 0x100000000LL
        );
    }
    return static_cast<std::int32_t>(x);
}

// alu
std::uint32_t ALU(std::uint32_t x, std::uint32_t y, std::string operation) {
    if (operation == "add" || operation == "addi") {
        return x + y & mask;
    } 
    else if (operation == "sub" || operation == "subi") {
        return x - y & mask;
    }
    else if (operation == "and" || operation == "andi" || operation == "andn") {
        return x & y;
    }
    else if (operation == "or" || operation == "ori" || operation == "orn") {
        return x | y;
    }
    else if (operation == "xor" || operation == "xori" || operation == "xnor") {
        return x ^ y;
    }
    else if (operation == "not") {
        return ~x;
    }
    else if (operation == "<<") {
        return x << y & mask;
    }
    else if (operation == ">>") {
        return x >> y;
    }
    else if (operation == "rol") {
        y %= 32;
        return ((x << y) | (x >> (32 - y))) & mask;
    }
    else if (operation == "ror") {
        y %= 32;
        return ((x >> y) | (x << (32 - y))) & mask;
    }
    else if (operation == "uml") {
        return x * y & mask;
    }
    else if (operation == "udv") {
        if (y == 0) {
            throw "Zero division error"; 
        };
        return x / y;
    }
    else if (operation == "sml") {
        x = signed32(x);
        y = signed32(y);
        return x * y & mask;
    }
    else if (operation == "sdv") {
        if (y == 0) {
            throw "Zero division error";
        };
        x = signed32(x);
        y = signed32(y);
        return x / y;
    }
    else if (operation == "rem") {
        if (y == 0) {
            throw std::runtime_error("Zero division error");
        };
        return x % y;
    }
    else {
        throw "invalid instruction";
    }
};
// above declaration of parse_operand so encode can see it
Operand parse_operand(const std::string& x);

// dreaded encode
Instruction encode(const std::vector<std::string>& parts) {
    const std::string& instruction = parts[0];
    std::vector<Operand> operands;

    for (std::size_t i = 1; i < parts.size(); i++) {
        operands.push_back(parse_operand(parts[i]));
    }

    Instruction result;
    result.opcode = isa.at(instruction);

    for (const Operand& operand : operands) {

        if (operand.type == OperandType::REGISTER) {

            if (reg_codes.contains(operand.value)) {

                EncodedOperand encoded_operands;
                encoded_operands.type = "reg";
                encoded_operands.value = reg_codes.at(operand.value);

                result.operands.push_back(encoded_operands);
            }
        }
        else if (operand.type == OperandType::INT) {
            std::size_t pos = 0;

            unsigned long long parsed = std::stoull(operand.value, &pos, 0);

            if (pos != operand.value.size() || parsed > UINT32_MAX || operand.value.empty() || operand.value[0] == '-') {
                throw std::invalid_argument("invalid imm");
            };

            EncodedOperand encoded_operand;
            encoded_operand.type = "imm";
            encoded_operand.value = static_cast<std::uint32_t>(parsed);

            result.operands.push_back(encoded_operand);
        }
        else {
            throw std::invalid_argument("invalid operand");
        }
    }
    return result;
}

// fuck off i need to make a helper for execute()
std::uint32_t get_operand_value(const EncodedOperand& operand) {
    if (operand.type == "reg") {
        if (operand.value >= reg.size()) {
            throw std::invalid_argument("invalid register");
        };
        return reg[operand.value];
    };

    if (operand.type == "imm") {
        return operand.value;
    };

    throw std::invalid_argument("invalid operand type");
};

// time for parse operand.
Operand parse_operand(const std::string& x) {
    if (reg_codes.contains(x)) {
        return {OperandType::REGISTER, x};
    }
    std::string body = x;

    while (!body.empty() && (body[0] == '+' || body[0] == '-')) {
        body.erase(0, 1);
    };
    try {
        size_t pos;
        unsigned long long value;
        if (body.starts_with("0x") || body.starts_with("0b") || body.starts_with("0o")) {
            int base = 16;
            if (body[1] == 'b') base = 2;
            if (body[1] == 'o') base = 8;

            value = std::stoull(x, &pos, 0);
        } else {
            value = std::stoull(x, &pos, 10);
        }

        if (pos != x.size() || value < -2147483648LL || value > 4294967295LL) {
            throw std::invalid_argument("imm out of range");
        }

        return {OperandType::INT, std::to_string(value)};
    } catch (const std::invalid_argument&) {
        throw;
    };
}

DecodedOperand decode(const Instruction& instruction) {
    int opcode = instruction.opcode;
    const auto& operands = instruction.operands;
    std::string operation;
    std::vector<std::string> keys;

    for (const auto& [name, code] : isa) {
        if (code == opcode) {
            operation = name;
            break;
        }
    }
    std::vector<std::string> decoded_operands;

    for (const auto& [operand_type, value] : operands) {
        if (operand_type == "reg") {
            decoded_operands.push_back(reg_names[value]);
        }
        else if (operand_type == "imm") {
            decoded_operands.push_back(std::to_string(value));
        }   
    }
    return {operation, decoded_operands};
}

// read instruction
Instruction read_instruction(const int address) {
    return instruction_memory[address];
}

int main() {
    std::cout << "Hello C++!";
    std::ifstream file("/home/voxelas/Desktop/Voxl_ie286/atlas/program.asm");

    if (!file.is_open()) {
        throw std::runtime_error("failed to open program.asm");
    }

    std::string line;
    std::string parts;

    while (std::getline(file, line)) {
        if (auto pos = line.find_first_of("#;"); pos != std::string::npos) {
            line.erase(pos);
        };

        std::string s = line;
        std::replace(s.begin(), s.end(), ',', ' ');

        std::istringstream iss(s);
        std::vector<std::string> parts;
        for (std::string word; iss >> word; ) {
            parts.push_back(word);
        }

        if (!parts.empty()) {
            std::vector<Operand> operands;
            for (const auto& part : parts) {
                operands.push_back(parse_operand(part));
            }
            instruction_memory.push_back(encode(parts));
        }
    }

    int pc = 0;
    Instruction ir{};
    bool halted = false;
    bool zero_flag = false;
    std::stack<int> stack;

    std::array diops = {"add","sub","and","or","xor","<<",">>","rol","ror","uml","udv","sml","sdv", "rem"};
    std::array imm_diops = {"addi","subi","andi","ori","xori","remi"};
    std::array notop = {"andn", "orn", "xnor"};
    std::array shop = {"sh1add", "sh2add", "sh3add"};

    auto execute = [&](const std::string& operation, std::vector<EncodedOperand>& operands) ->  ExecuteResult {
        if (std::find(diops.begin(), diops.end(), operation) != diops.end()) {
            const auto& dest = operands[0];
            const auto& src = operands[1];

            reg[dest.value] = ALU(
                reg[dest.value],
                get_operand_value(src),
                operation
            );

            zero_flag = (reg[dest.value] == 0);
        }
        else if (std::find(shop.begin(), shop.end(), operation) != shop.end()) {
            const auto& dest = operands[0];
            const auto& src = operands[1];
            const auto& src2 = operands[2];

            reg[dest.value] = (get_operand_value(src) << int(operation[2]) + get_operand_value(src2)) & 0xFFFFFFFF;

            zero_flag = (reg[dest.value] == 0);
        }
        else if (std::find(imm_diops.begin(), imm_diops.end(), operation) != imm_diops.end()) {
            const auto& dest = operands[0];
            const auto& value = operands[1];

            reg[dest.value] = ALU(
                reg[dest.value],
                get_operand_value(value),
                operation
            );

            zero_flag = (reg[dest.value] == 0);
        }
        else if (std::find(notop.begin(), notop.end(), operation) != notop.end()) {
            const auto& dest = operands[0];
            const auto& src = operands[1];
            const auto& src2 = operands[2];

            reg[dest.value] = ALU(
                get_operand_value(src),
                (~(get_operand_value(src2))),
                operation
            );

            zero_flag = (reg[dest.value] == 0);
        }
        else if (operation == "nop") {
            ;
        }
        else if (operation == "halt") {
            return { ResultType::STRING, false, "halt" };
        }
        else if (operation == "jmp") {
            std::uint32_t target = get_operand_value(operands[0]);
            return { ResultType::TUPLE, false, "", {}, "jump", static_cast<int>(target)};
        }
        else if (operation == "branch") {
            std::uint32_t target = get_operand_value(operands[0]);
            if (zero_flag == true) {
                return { ResultType::TUPLE, false, "", {}, "jump", static_cast<int>(target)};
            }
        }
        else if (operation == "not") {
            const auto& dest =  operands[0];

            reg[dest.value] = (-reg[dest.value]) & mask;

            zero_flag = (reg[dest.value] == 0);
        }
        else if (operation == "dec") {
            const auto& dest = operands[0];

            reg[dest.value] = reg[dest.value] - 1 & mask;

            zero_flag = (reg[dest.value] == 0);
        }
        else if (operation == "inc") {
            const auto& dest = operands[0];

            reg[dest.value] = reg[dest.value] + 1 & mask;

            zero_flag = (reg[dest.value] == 0);
        }
        else if (operation == "load") {
            const auto& dest = operands[0];
            const auto& src = operands[1];

            reg[dest.value] = get_operand_value(src) & mask;

            zero_flag = (reg[dest.value] == 0);
        }
        else if (operation == "loadi") {
            const auto& dest = operands[0];
            const auto& value = operands[1];

            reg[dest.value] = get_operand_value(value) & mask;

            zero_flag = (reg[dest.value] == 0);
        }
        else if (operation == "neg") {
            const auto& dest = operands[0];

            reg[dest.value] = -get_operand_value(dest) & mask;

            zero_flag = (reg[dest.value] == 0);
        }
        else if (operation == "clr") {
            const auto& dest = operands[0];

            reg[dest.value] = 0;

            zero_flag = (reg[dest.value] == 0);
        }
        else if (operation == "loop") {
            const auto& dest = operands[0];
            std::uint32_t address = get_operand_value(operands[1]);

            reg[dest.value] = (get_operand_value(dest) - 1) & mask;

            zero_flag = (reg[dest.value] == 0);

            if (reg[dest.value] == 0) {
                return { ResultType::TUPLE, false, "", {}, "jump", static_cast<int>(address)};
            }
        }
        else if (operation == "call") {
            std::uint32_t address = get_operand_value(operands[0]);

            stack.push(pc + 1);

            return { ResultType::TUPLE, false, "", {}, "jump", static_cast<int>(address)};
        }
        else if (operation == "ret") {
            if (stack.empty()) {
                throw std::runtime_error("stack is empty");
            };

            uint32_t return_address = stack.top();
            stack.pop();

            return { ResultType::TUPLE, false, "", {}, "jump", static_cast<int>(return_address)};
        }
        else if (operation == "mov") {
            const auto& dest = operands[0];
            const auto& src = operands[1];

            reg[dest.value] = get_operand_value(src) & mask;

            zero_flag = (reg[dest.value] == 0);
        }
        return {
            ResultType::BOOL,
            false,
            ""
        };
    };

    auto fetch = [&](){
        ir = read_instruction(pc);
    };

    auto step = [&](){
        if (halted) {
            return;
        };

        if (pc < 0 || pc >= static_cast<int>(instruction_memory.size())) {
            halted = true;
            return;
        };

        fetch();

        DecodedOperand decoded = decode(ir);

        ExecuteResult result = execute(decoded.operation, ir.operands);
        if (result.type == ResultType::STRING &&  result.string_value == "halt") {
            halted = true;
        }

        else if (result.type == ResultType::TUPLE) {
            std::string kind = result.kind;
            int target = result.target;

            if (target < 0 || target >= static_cast<int>(instruction_memory.size())) {
                throw std::invalid_argument("target is invalid");
            }

            pc = target;
        }
        else {
            pc++;
        }
    };

    auto run = [&](int max_steps = 1000000) {
        for (int i = 0; i < max_steps; i++) {
            step();
        };
        if (halted) {
            return;
        };

        throw std::invalid_argument("maximum step count exceeded");
    };

    reg[0] = 2;
    reg[1] = 1;
    run();

    std::cout << "register data: \n";

    for (int i = 0; i < 32; i++) {
        std::cout << reg_names[i] << ":" << reg[i] << '\n';
    }
}