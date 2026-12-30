#include "ueec_link_binding.h"
#include "ueec_link_container.h"

#include <stdio.h>
#include <string.h>

#define BUFFER_CAPACITY 512u

static unsigned passed;
static unsigned failed;

typedef struct {
    uint8_t data[BUFFER_CAPACITY];

    ueec_link_input input;

} fixture;

static void report(const char *name, bool ok)
{
    printf("%-52s %s\n",
           name, ok ? "PASS" : "FAIL");

    if (ok)
        ++passed;
    else
        ++failed;
}

static bool load_fixture(
    const char *path,
    fixture *result
)
{
    FILE *file = fopen(path, "rb");

    if (!file)
        return false;

    size_t size = fread(
        result->data, 1,
        sizeof(result->data),
        file
    );

    bool ok = fgetc(file) == EOF &&
              !ferror(file);

    fclose(file);

    return ok &&
        ueec_link_input_read(
            result->data,
            size,
            &result->input
        ) == UEEC_LINK_INPUT_OK;
}

static const ueec_reader_section *find_section(
    const fixture *fixture,
    uint16_t type
)
{
    const ueec_package_view *package =
        &fixture->input.package;

    for (size_t i = 1;
         i < package->section_count;
         ++i) {

        if (package->sections[i].header.type == type)
            return &package->sections[i];
    }

    return NULL;
}

static ueec_writer_section borrow_section(
    const ueec_reader_section *section
)
{
    return (ueec_writer_section) {
        .header = section->header,
        .payload = section->payload,
        .payload_size =
            (size_t)section->storage.file_data_size
    };
}

static bool make_library(
    const fixture *app,
    const fixture *math,
    const char *name,
    const char *dependency,
    fixture *result
)
{
    if (strlen(name) != 4 ||
        (dependency && strlen(dependency) != 4))
        return false;

    const ueec_reader_section *code =
        find_section(
            math, UEEC_SECTION_CODE
        );

    const ueec_reader_section *exports =
        find_section(
            math, UEEC_SECTION_EXPORT
        );

    const ueec_reader_section *init =
        find_section(
            app, UEEC_SECTION_INIT_DATA
        );

    const ueec_reader_section *imports =
        find_section(
            app, UEEC_SECTION_IMPORT
        );

    if (!code || !exports ||
        (dependency && (!init || !imports)))
        return false;

    uint8_t import_data[128];

    ueec_writer_section sections[5] = {0};

    sections[0].header.type =
        UEEC_SECTION_HEADER;

    sections[1] = borrow_section(code);

    size_t section_count = 3;

    if (dependency) {

        size_t size =
            (size_t)imports->header.data_size;

        if (size < 12 ||
            size > sizeof(import_data) ||
            memcmp(
                imports->payload + 8,
                "math", 4
            ) != 0)
            return false;

        memcpy(
            import_data,
            imports->payload,
            size
        );

        memcpy(
            import_data + 8,
            dependency,
            4
        );

        sections[2] = borrow_section(init);
        sections[3] = borrow_section(exports);
        sections[4] = borrow_section(imports);

        sections[4].payload = import_data;

        section_count = 5;

    } else {

        sections[2] = borrow_section(exports);
    }

    ueec_package_hdr package = {
        .user_mode = 1,
        .library = 1,
        .machine_type = 0,
        .machine = 10,
        .system_type = 2,
        .system = 2,
        .section_count = section_count - 1
    };

    ueec_package_info mappings[4];

    for (size_t i = 0;
         i < section_count - 1;
         ++i) {

        mappings[i] = (ueec_package_info) {
            .package = 0,
            .section = (uint32_t)(i + 1)
        };
    }

    const uint8_t length = 4;
    const uint16_t index = 0;

    ueec_container_layout layout;

    if (ueec_calculate_layout(
            UEEC_FORMAT_16,
            1,
            section_count - 1,
            section_count,
            1, 4,
            &layout
        ) != UEEC_WIRE_OK)
        return false;

    sections[0].header.data_size =
        layout.metadata_size;

    sections[0].header.section_size =
        layout.metadata_size;

    ueec_writer_input input = {
        .header = {
            .magic = UEEC_MAGIC_INIT,
            .version = UEEC_VERSION,
            .endian = UEEC_ENDIAN_LITTLE,
            .format = UEEC_FORMAT_16,
            .packages = 1,
            .names = 1
        },

        .packages = &package,
        .package_count = 1,

        .mappings = mappings,
        .mapping_count = section_count - 1,

        .sections = sections,
        .section_count = section_count,

        .name_lengths = &length,
        .name_count = 1,

        .name_indexes = &index,
        .name_index_count = 1,

        .name_data = (const uint8_t *)name,
        .name_data_size = length
    };

    size_t written;

    return ueec_write_container(
        &input,
        result->data,
        sizeof(result->data),
        &written
    ) == UEEC_WIRE_OK &&
        ueec_link_input_read(
            result->data,
            written,
            &result->input
        ) == UEEC_LINK_INPUT_OK;
}

static bool empty(
    const ueec_link_binding *binding
)
{
    return !binding->built &&
           binding->root_package_index == 0 &&
           binding->library_count == 0 &&
           binding->bindings.count == 0 &&
           binding->bindings.bindings == NULL &&
           binding->bindings.order.count == 0;
}

static bool matches(
    const ueec_symbol_binding *binding,
    ueec_registry_id consumer,
    uint32_t destination_global,
    uint64_t destination_offset,
    ueec_registry_id provider,
    uint32_t source_global,
    uint64_t source_offset
)
{
    return binding->consumer_id == consumer &&
           binding->destination_local_section == 2 &&
           binding->destination_global_section ==
               destination_global &&
           binding->destination_offset ==
               destination_offset &&
           binding->provider_id == provider &&
           binding->symbol.local_section == 1 &&
           binding->symbol.global_section ==
               source_global &&
           binding->symbol.offset == source_offset &&
           binding->symbol.section_type ==
               UEEC_SECTION_CODE;
}

static bool expect(
    const ueec_link_input *inputs,
    size_t count,
    uint16_t root,
    ueec_link_binding_status expected
)
{
    ueec_link_container output = {0};

    if (ueec_link_container_build(
            inputs, count, &output
        ) != UEEC_LINK_CONTAINER_OK)
        return false;

    ueec_link_binding binding = {0};

    ueec_link_binding_status status =
        ueec_link_binding_build(
            output.data,
            output.size,
            root,
            &binding
        );

    bool ok =
        status == expected &&
        (
            expected == UEEC_LINK_BINDING_OK
            ? binding.built
            : empty(&binding)
        );

    ueec_link_binding_destroy(&binding);
    ueec_link_container_destroy(&output);

    return ok;
}

static bool make_missing_symbol(
    const fixture *app,
    fixture *result
)
{
    size_t size = app->input.container.size;

    if (size > sizeof(result->data))
        return false;

    memcpy(
        result->data, app->data, size
    );

    const ueec_reader_section *section =
        find_section(app, UEEC_SECTION_IMPORT);

    if (!section)
        return false;

    size_t found = 0;

    for (size_t i = 0;
         i + 8 <= section->header.data_size;
         ++i) {

        uint8_t *position =
            result->data +
            section->file_offset + i;

        if (memcmp(
                position, "multiply", 8
            ) == 0) {

            memcpy(position, "subtract", 8);

            ++found;
        }
    }

    return found == 1 &&
        ueec_link_input_read(
            result->data, size,
            &result->input
        ) == UEEC_LINK_INPUT_OK;
}

static bool check_chain(
    const fixture *app,
    const fixture *math
)
{
    enum { LIBRARIES = 12 };

    fixture nodes[LIBRARIES];

    char names[LIBRARIES][5];

    ueec_link_input inputs[LIBRARIES + 1];

    memcpy(names[0], "math", 5);

    for (size_t i = 1; i < LIBRARIES; ++i) {

        if (snprintf(
                names[i],
                sizeof(names[i]),
                "L%03zu", i
            ) != 4)
            return false;
    }

    inputs[0] = app->input;

    for (size_t i = 0; i < LIBRARIES; ++i) {

        const char *dependency =
            i + 1 < LIBRARIES
            ? names[i + 1]
            : NULL;

        if (!make_library(
                app, math,
                names[i],
                dependency,
                &nodes[i]
            ))
            return false;

        inputs[i + 1] =
            nodes[i].input;
    }

    ueec_link_container output = {0};

    ueec_link_binding binding = {0};

    bool ok =
        ueec_link_container_build(
            inputs,
            LIBRARIES + 1,
            &output
        ) == UEEC_LINK_CONTAINER_OK &&
        ueec_link_binding_build(
            output.data,
            output.size,
            0,
            &binding
        ) == UEEC_LINK_BINDING_OK &&
        binding.library_count == LIBRARIES &&
        binding.bindings.count == 24 &&
        binding.bindings.order.count == LIBRARIES;

    for (size_t i = 0;
         ok && i < LIBRARIES;
         ++i) {

        ueec_registry_id consumer =
            (ueec_registry_id)(LIBRARIES - i - 1);

        ueec_registry_id provider =
            (ueec_registry_id)(consumer + 1);

        uint32_t destination =
            consumer == 0
            ? 2
            : 5u + 4u * (consumer - 1u);

        uint32_t source =
            4u + 4u * (provider - 1u);

        ok =
            binding.library_packages[i] == i + 1 &&
            binding.bindings.order.ids[i] ==
                LIBRARIES - i &&
            matches(
                &binding.bindings.bindings[2 * i],
                consumer, destination, 0,
                provider, source, 0
            ) &&
            matches(
                &binding.bindings.bindings[2 * i + 1],
                consumer, destination, 8,
                provider, source, 16
            );
    }

    ueec_link_binding_destroy(&binding);
    ueec_link_container_destroy(&output);

    return ok;
}

int main(void)
{
    fixture app;
    fixture math;
    fixture exit_program;
    fixture mixed_program;

    if (!load_fixture(
            "../11_elf_to_ueec/app.ueec", &app
        ) ||
        !load_fixture(
            "../11_elf_to_ueec/libmath.ueec", &math
        ) ||
        !load_fixture(
            "../11_elf_to_ueec/exit.ueec", &exit_program
        ) ||
        !load_fixture(
            "../11_elf_to_ueec/mixed.ueec", &mixed_program
        )) {

        fprintf(stderr, "Fixture loading failed\n");

        return 1;
    }

    ueec_link_input pair[] = {
        app.input, math.input
    };

    ueec_link_container output = {0};

    ueec_link_binding binding = {0};

    bool built =
        ueec_link_container_build(
            pair, 2, &output
        ) == UEEC_LINK_CONTAINER_OK &&
        ueec_link_binding_build(
            output.data,
            output.size,
            0,
            &binding
        ) == UEEC_LINK_BINDING_OK;

    report("Integrated application-library binding",
        built &&
        binding.built &&
        binding.root_package_index == 0 &&
        binding.library_count == 1 &&
        binding.bindings.count == 2
    );

    report("Registry ID to package index mapping",
        built &&
        binding.library_packages[0] == 1
    );

    report("Dependency-first order",
        built &&
        binding.bindings.order.count == 1 &&
        binding.bindings.order.ids[0] == 1
    );

    report("Exact global symbol bindings",
        built &&
        binding.bindings.count == 2 &&
        matches(
            &binding.bindings.bindings[0],
            0, 2, 0, 1, 4, 0
        ) &&
        matches(
            &binding.bindings.bindings[1],
            0, 2, 8, 1, 4, 16
        )
    );

    report("Existing binding result preserved",
        built &&
        ueec_link_binding_build(
            output.data,
            output.size,
            0,
            &binding
        ) == UEEC_LINK_BINDING_INVALID_ARGUMENT &&
        binding.bindings.count == 2
    );

    ueec_link_container_destroy(&output);

    report("Binding plan independent of source buffer",
        built &&
        binding.bindings.count == 2 &&
        matches(
            &binding.bindings.bindings[1],
            0, 2, 8, 1, 4, 16
        )
    );

    ueec_link_binding_destroy(&binding);

    report("Destroy resets binding result",
        empty(&binding)
    );

    ueec_link_binding_destroy(&binding);
    ueec_link_binding_destroy(NULL);

    ueec_link_input reverse[] = {
        math.input, app.input
    };

    built =
        ueec_link_container_build(
            reverse, 2, &output
        ) == UEEC_LINK_CONTAINER_OK &&
        ueec_link_binding_build(
            output.data,
            output.size,
            1,
            &binding
        ) == UEEC_LINK_BINDING_OK;

    report("Root selected at nonzero package index",
        built &&
        binding.root_package_index == 1 &&
        binding.library_packages[0] == 0
    );

    report("Reversed global section bindings",
        built &&
        binding.bindings.count == 2 &&
        matches(
            &binding.bindings.bindings[0],
            0, 4, 0, 1, 1, 0
        ) &&
        matches(
            &binding.bindings.bindings[1],
            0, 4, 8, 1, 1, 16
        )
    );

    ueec_link_binding_destroy(&binding);
    ueec_link_container_destroy(&output);

    report("Program without dependencies",
        expect(
            &exit_program.input, 1, 0,
            UEEC_LINK_BINDING_OK
        )
    );

    report("Missing library rejected",
        expect(
            &app.input, 1, 0,
            UEEC_LINK_BINDING_MISSING_LIBRARY
        )
    );

    report("Library cannot be program root",
        expect(
            pair, 2, 1,
            UEEC_LINK_BINDING_INVALID_ROOT
        )
    );

    report("Out-of-range root index rejected",
        expect(
            pair, 2, 2,
            UEEC_LINK_BINDING_INVALID_ROOT
        )
    );

    ueec_link_input multiple[] = {
        app.input,
        math.input,
        mixed_program.input
    };

    report("First independent program root",
        expect(
            multiple, 3, 0,
            UEEC_LINK_BINDING_OK
        )
    );

    report("Second independent program root",
        expect(
            multiple, 3, 2,
            UEEC_LINK_BINDING_OK
        )
    );

    fixture missing;

    bool ready = make_missing_symbol(
        &app, &missing
    );

    ueec_link_input missing_pair[2];

    if (ready) {

        missing_pair[0] = missing.input;
        missing_pair[1] = math.input;
    }

    report("Missing symbol rejected",
        ready &&
        expect(
            missing_pair, 2, 0,
            UEEC_LINK_BINDING_MISSING_SYMBOL
        )
    );

    fixture bridge;
    fixture leaf;
    fixture cyclic;
    fixture dead;

    ready =
        make_library(
            &app, &math,
            "math", "leaf",
            &bridge
        ) &&
        make_library(
            &app, &math,
            "leaf", NULL,
            &leaf
        ) &&
        make_library(
            &app, &math,
            "math", "math",
            &cyclic
        ) &&
        make_library(
            &app, &math,
            "dead", "lost",
            &dead
        );

    report("Synthetic dependency libraries constructed",
        ready
    );

    if (!ready)
        return 1;

    ueec_link_input transitive[] = {
        app.input, bridge.input, leaf.input
    };

    built =
        ueec_link_container_build(
            transitive, 3, &output
        ) == UEEC_LINK_CONTAINER_OK &&
        ueec_link_binding_build(
            output.data,
            output.size,
            0,
            &binding
        ) == UEEC_LINK_BINDING_OK;

    report("Transitive dependency ordering",
        built &&
        binding.library_count == 2 &&
        binding.bindings.order.count == 2 &&
        binding.bindings.order.ids[0] == 2 &&
        binding.bindings.order.ids[1] == 1
    );

    report("All transitive global bindings",
        built &&
        binding.bindings.count == 4 &&
        matches(
            &binding.bindings.bindings[0],
            1, 5, 0, 2, 8, 0
        ) &&
        matches(
            &binding.bindings.bindings[1],
            1, 5, 8, 2, 8, 16
        ) &&
        matches(
            &binding.bindings.bindings[2],
            0, 2, 0, 1, 4, 0
        ) &&
        matches(
            &binding.bindings.bindings[3],
            0, 2, 8, 1, 4, 16
        )
    );

    ueec_link_binding_destroy(&binding);
    ueec_link_container_destroy(&output);

    report("Missing transitive provider rejected",
        expect(
            transitive, 2, 0,
            UEEC_LINK_BINDING_MISSING_LIBRARY
        )
    );

    ueec_link_input cycle[] = {
        app.input, cyclic.input
    };

    report("Dependency cycle rejected",
        expect(
            cycle, 2, 0,
            UEEC_LINK_BINDING_CYCLE
        )
    );

    ueec_link_input unused[] = {
        app.input, math.input, dead.input
    };

    report("Unused unresolved library ignored",
        expect(
            unused, 3, 0,
            UEEC_LINK_BINDING_OK
        )
    );

    report("Twelve-library chain and 24 global bindings",
        check_chain(&app, &math)
    );

    report("NULL input rejected",
        ueec_link_binding_build(
            NULL, 0, 0, &binding
        ) == UEEC_LINK_BINDING_INVALID_ARGUMENT &&
        empty(&binding)
    );

    report("Truncated container rejected",
        ueec_link_binding_build(
            app.data, 1, 0, &binding
        ) == UEEC_LINK_BINDING_INVALID_CONTAINER &&
        empty(&binding)
    );

    printf("\nPassed: %u\n", passed);
    printf("Failed: %u\n", failed);
    printf("Total:  %u\n", passed + failed);

    return failed ? 1 : 0;
}
