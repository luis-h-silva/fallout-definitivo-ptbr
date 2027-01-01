#ifndef FALLOUT_INT_EXPORT_H_
#define FALLOUT_INT_EXPORT_H_

#include <string>
#include <vector>

#include "int/intrpret.h"

namespace fallout {

int exportStoreVariable(Program* program, const char* identifier, ProgramValue& value);
int exportFetchVariable(Program* program, const char* name, ProgramValue& value);
int exportExportVariable(Program* program, const char* identifier);
void initExport();
void exportClose();
Program* exportFindProcedure(const char* identifier, int* addressPtr, int* argumentCountPtr);
int exportExportProcedure(Program* program, const char* identifier, int address, int argumentCount);
void exportClearAllVariables();

// PT-BR: to save and load the variables which scripts share.
struct ExportedValue {
    std::string name;
    ProgramValue value;
    bool isText;
    std::string text;
};

std::vector<ExportedValue> exportGetAllVariables();
void exportForgetPointer(void* pointer);
void exportStoreText(const char* identifier, const char* text);

} // namespace fallout

#endif /* FALLOUT_INT_EXPORT_H_ */
