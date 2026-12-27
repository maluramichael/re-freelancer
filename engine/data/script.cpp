// The bytecode layout and the opcode numbers follow lundump.c and lopcodes.h of Lua 3.2 (TeCGraf, PUC-Rio); the
// loader and the few instructions here are our own.
#include "data/script.h"

#include <cctype>
#include <cstdlib>
#include <stdexcept>

#include "core/byte_view.h"
#include "core/text.h"

namespace fl {

namespace {

constexpr int kMaxDepth = 32;
// The limit of Lua 3.2 for one function. It also bounds how deep tables can sit in each other.
constexpr size_t kMaxStack = 256;

enum Op : std::uint8_t {
    End = 0,
    NumberW = 6,
    Number,
    NegativeW,
    Negative,
    ConstantW,
    Constant,
    GlobalW = 14,
    Global,
    TableW = 21,
    Table,
    SetGlobalW = 24,
    SetGlobal,
    SetList = 29,
    SetMap,
    Add = 37,
};

ScriptValue named(std::string text) {
    ScriptValue value;
    value.text = std::move(text);
    return value;
}

ScriptValue numbered(double number) {
    ScriptValue value;
    value.number = number;
    return value;
}

ScriptValue empty_table() {
    ScriptValue value;
    value.table = true;
    return value;
}

// Flags are added up ("LIT_DYNAMIC + LIT_AMBIENT"): their numbers are not in the data, so the names are joined.
ScriptValue added(const ScriptValue& a, const ScriptValue& b) {
    if (a.text.empty() && b.text.empty()) return numbered(a.number + b.number);
    return named(a.text + "+" + b.text);
}

// Big-endian reads along a compiled chunk.
struct Reader {
    ByteView view;
    size_t at = 0;

    unsigned byte() { return view.read<std::uint8_t>(at++); }
    unsigned word() {
        const unsigned high = byte();
        return high << 8 | byte();
    }
    size_t count() {
        const size_t high = word();
        return high << 16 | word();
    }
    ByteView block(size_t length) {
        const ByteView out = view.slice(at, length);
        at += length;
        return out;
    }
    std::string bytes(size_t length) {
        const ByteView out = block(length);
        return std::string(reinterpret_cast<const char*>(out.data), out.size);
    }
    // Stored with its terminator.
    std::string string() {
        std::string out = bytes(count());
        if (!out.empty()) out.pop_back();
        return out;
    }
};

struct Function {
    ByteView code;
    std::vector<ScriptValue> constants;
};

Function load_function(Reader& in) {
    Function function;
    in.count();   // line
    in.string();  // source name
    function.code = in.block(in.count());
    for (size_t local = in.count(); local > 0; --local) {
        in.count();
        in.string();
    }
    for (size_t left = in.count(); left > 0; --left) {
        const unsigned type = in.byte();
        if (type == 1) {
            function.constants.push_back(numbered(std::strtod(in.bytes(in.byte()).c_str(), nullptr)));
        } else if (type == 2) {
            function.constants.push_back(named(in.string()));
        } else if (type == 6) {
            function.constants.emplace_back();
        } else {
            throw std::runtime_error("script with a function inside");
        }
    }
    return function;
}

class Machine {
public:
    explicit Machine(const Function& function) : function_(function), code_{function.code, 2} {}

    // The code starts with the stack size and the parameter count, which a plain chunk does not need.
    ScriptValue run() {
        for (unsigned op = code_.byte(); op != End; op = code_.byte()) {
            step(static_cast<Op>(op));
            if (stack_.size() > kMaxStack) throw std::runtime_error("script stack is full");
        }
        return std::move(globals_);
    }

private:
    void step(Op op) {
        const bool wide =
            op == NumberW || op == NegativeW || op == ConstantW || op == GlobalW || op == TableW || op == SetGlobalW;
        switch (op) {
            case NumberW:
            case Number:
                stack_.push_back(numbered(argument(wide)));
                break;
            case NegativeW:
            case Negative:
                stack_.push_back(numbered(-static_cast<double>(argument(wide))));
                break;
            case ConstantW:
            case Constant:
                stack_.push_back(constant(argument(wide)));
                break;
            case GlobalW:
            case Global:
                stack_.push_back(named(constant(argument(wide)).text));
                break;
            case TableW:
            case Table:
                argument(wide);  // the size to reserve
                stack_.push_back(empty_table());
                break;
            case SetGlobalW:
            case SetGlobal: {
                ScriptValue value = pop();
                value.key = constant(argument(wide)).text;
                globals_.items.push_back(std::move(value));
                break;
            }
            case SetList:
                set_list();
                break;
            case SetMap:
                set_map();
                break;
            case Add: {
                const ScriptValue second = pop();
                const ScriptValue first = pop();
                stack_.push_back(added(first, second));
                break;
            }
            default:
                throw std::runtime_error("unknown instruction in a script");
        }
    }

    unsigned argument(bool wide) { return wide ? code_.word() : code_.byte(); }

    const ScriptValue& constant(size_t index) const {
        if (index >= function_.constants.size()) throw std::runtime_error("constant outside the script");
        return function_.constants[index];
    }

    ScriptValue pop() {
        if (stack_.empty()) throw std::runtime_error("script stack is empty");
        ScriptValue value = std::move(stack_.back());
        stack_.pop_back();
        return value;
    }

    // The table below the topmost `values` entries of the stack.
    ScriptValue& table_below(size_t values) {
        if (stack_.size() <= values) throw std::runtime_error("script stack is empty");
        return stack_[stack_.size() - values - 1];
    }

    // Entries arrive in blocks and in order, so the block number is not needed.
    void set_list() {
        code_.byte();
        const size_t count = code_.byte();
        ScriptValue& table = table_below(count);
        for (size_t at = stack_.size() - count; at < stack_.size(); ++at) table.items.push_back(std::move(stack_[at]));
        stack_.resize(stack_.size() - count);
    }

    void set_map() {
        const size_t pairs = code_.byte() + 1;
        ScriptValue& table = table_below(pairs * 2);
        for (size_t at = stack_.size() - pairs * 2; at < stack_.size(); at += 2) {
            ScriptValue value = std::move(stack_[at + 1]);
            value.key = stack_[at].text;
            table.items.push_back(std::move(value));
        }
        stack_.resize(stack_.size() - pairs * 2);
    }

    const Function& function_;
    Reader code_;
    std::vector<ScriptValue> stack_;
    ScriptValue globals_ = empty_table();
};

// The text form: `name = value` with numbers, strings, constants, tables, `+` and `--` comments.
class TextParser {
public:
    explicit TextParser(std::string source) : source_(std::move(source)) {}

    ScriptValue run() {
        ScriptValue globals = empty_table();
        for (skip(); at_ < source_.size(); skip()) {
            const std::string name = word();
            if (name.empty() || !eat('=')) throw std::runtime_error("script text: assignment expected");
            ScriptValue value = sum(0);
            value.key = name;
            globals.items.push_back(std::move(value));
            eat(';');
        }
        return globals;
    }

private:
    void skip() {
        for (;;) {
            while (at_ < source_.size() && std::isspace(static_cast<unsigned char>(source_[at_]))) ++at_;
            if (source_.compare(at_, 2, "--") != 0) return;
            while (at_ < source_.size() && source_[at_] != '\n') ++at_;
        }
    }

    bool eat(char expected) {
        skip();
        if (at_ >= source_.size() || source_[at_] != expected) return false;
        ++at_;
        return true;
    }

    std::string word() {
        skip();
        const size_t from = at_;
        while (at_ < source_.size() && (std::isalnum(static_cast<unsigned char>(source_[at_])) || source_[at_] == '_'))
            ++at_;
        return source_.substr(from, at_ - from);
    }

    ScriptValue sum(int depth) {
        ScriptValue value = single(depth);
        while (eat('+')) value = added(value, single(depth));
        return value;
    }

    ScriptValue single(int depth) {
        if (depth > kMaxDepth) throw std::runtime_error("script text: nested too deeply");
        if (eat('{')) return table(depth + 1);
        if (eat('"')) return quoted();
        skip();
        const char* from = source_.c_str() + at_;
        char* end = nullptr;
        const double number = std::strtod(from, &end);
        if (end != from && (std::isdigit(static_cast<unsigned char>(*from)) || *from == '-' || *from == '.')) {
            at_ += static_cast<size_t>(end - from);
            return numbered(number);
        }
        const std::string name = word();
        if (name.empty()) throw std::runtime_error("script text: value expected");
        return named(name);
    }

    // Backslashes are taken as they are: the strings are names and paths.
    ScriptValue quoted() {
        const size_t end = source_.find('"', at_);
        if (end == std::string::npos) throw std::runtime_error("script text: open string");
        ScriptValue value = named(source_.substr(at_, end - at_));
        at_ = end + 1;
        return value;
    }

    ScriptValue table(int depth) {
        ScriptValue value = empty_table();
        while (!eat('}')) {
            skip();
            const size_t from = at_;
            std::string key = word();
            if (key.empty() || !eat('=')) {
                at_ = from;
                key.clear();
            }
            ScriptValue item = sum(depth);
            item.key = std::move(key);
            value.items.push_back(std::move(item));
            if (!eat(',')) eat(';');
        }
        return value;
    }

    std::string source_;
    size_t at_ = 0;
};

}  // namespace

const ScriptValue* ScriptValue::find(const char* name) const {
    for (const ScriptValue& item : items) {
        if (same_name(item.key, name)) return &item;
    }
    return nullptr;
}

ScriptValue parse_script(const Bytes& bytes) {
    if (bytes.empty() || bytes[0] != 0x1B) return TextParser(std::string(bytes.begin(), bytes.end())).run();
    Reader in{{bytes.data(), bytes.size()}, 1};
    if (in.bytes(3) != "Lua" || in.byte() != 0x32 || in.byte() != 0) {
        throw std::runtime_error("not a Lua 3.2 chunk as the game ships them");
    }
    const Function function = load_function(in);
    return Machine(function).run();
}

}  // namespace fl
